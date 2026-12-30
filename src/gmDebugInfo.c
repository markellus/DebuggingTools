/*
 * This is free and unencumbered software released into the public domain.
 *
 * Anyone is free to copy, modify, publish, use, compile, sell, or
 * distribute this software, either in source code form or as a compiled
 * binary, for any purpose, commercial or non-commercial, and by any
 * means.
 *
 * In jurisdictions that recognize copyright laws, the author or authors
 * of this software dedicate any and all copyright interest in the
 * software to the public domain. We make this dedication for the benefit
 * of the public at large and to the detriment of our heirs and
 * successors. We intend this dedication to be an overt act of
 * relinquishment in perpetuity of all present and future rights to this
 * software under copyright law.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 *
 * For more information, please refer to <https://unlicense.org>
 *
 * ---------------------------------------------------------------------
 *
 * gmDebugInfo.c - Maps code addresses to function names and source lines
 */

#include "gmDebugInfo.h"

#include "gmDwarfSupport.h"
#include "gmFunctionLoader.h"
#include "gmOSInterface.h"
#include "gmPdbSupport.h"

// OS (headers only, nothing is linked)
#include <windows.h>
#include <winternl.h>

// STD
#include <stddef.h>
#include <stdint.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// DEFINITIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * Number of modules that can be looked up until the next gmDebugInfoRelease.
 */
constexpr size_t MAX_MODULES = 512;

/**
 * Number of modules that can be loaded at the same time. Addresses in further modules are not found.
 */
constexpr size_t MAX_LOADED_MODULES = 1024;

/**
 * LDR_DLL_NOTIFICATION_REASON_LOADED, the other reason is LDR_DLL_NOTIFICATION_REASON_UNLOADED
 */
constexpr uint32_t DLL_LOADED = 1;

/**
 * Longer names are not demangled.
 */
constexpr size_t MAX_DEMANGLE_LENGTH = 2048;

/**
 * Modules with an absolute path > MAX_LONGPATH are cut off.
 */
constexpr uint16_t MAX_LONGPATH = 512;

constexpr const char LIBSTDCPP_MODULENAME[] = "libstdc++-6.dll";

constexpr const char LIBSTDCPP_DEMANGLE[] = "__gcclibcxx_demangle_callback";

/**
 * libstdc++ abi::__cxa_demangle
 */
typedef int (*DemangleCallback)(const char* p_cMangled, void (*p_output)(const char*, size_t, void*), void* p_opaque);

/**
 * Write position in a fixed char buffer. The last byte of the buffer is left for the terminating zero.
 */
typedef struct
{
  char* p_cPosition;
  size_t lLeft;
} TextOutput;

typedef struct
{
  const char* p_cBase;

  /**
   * Time stamp and size of the loaded image.
   */
  uint32_t uiTimeStamp;
  uint32_t uiImageSize;

  /**
   * nullptr if the module file can not be read.
   */
  gmDwarf* p_dwarf;

  /**
   * The PDB is only opened if p_dwarf does not have everything.
   */
  bool bPdbOpened;
  gmPdb* p_pdb;
} DebugModule;

typedef struct
{
  const char* p_cBase;
  size_t lSize;

  /**
   * The full path of the loaded module.
   */
  wchar_t p_wcPath[MAX_LONGPATH];
} LoadedModule;

/**
 * LDR_DLL_NOTIFICATION_DATA.
 */
typedef struct
{
  ULONG uiFlags;
  const UNICODE_STRING* p_fullDllName;
  const UNICODE_STRING* p_baseDllName;
  const char* p_cBase;
  ULONG uiSizeOfImage;
} DllNotificationData;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// VARIABLES
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * The modules looked up since the last gmDebugInfoRelease, with their open files.
 */
static DebugModule g_arrModules[MAX_MODULES];
static size_t g_lModules;

/**
 * All loaded modules. A module is removed before it is unmapped, so a lookup can read it as long as it holds the lock.
 */
static LoadedModule g_arrLoadedModules[MAX_LOADED_MODULES];
static size_t g_lLoadedModules;

/**
 * g_arrLoadedModules is kept up to date by onDllNotification
 */
static bool g_bTracking;

/**
 * TODO siehe header
 */
static void (*pg_onUnload)(const char* p_cBase, size_t lSize);

/**
 * Guards all variables here, gmDwarfSupport and gmPdbSupport.
 */
static SRWLOCK g_debugInfoLock = SRWLOCK_INIT;

/**
 * Pointer to libstdc++ abi::__cxa_demangle if that library is used
 */
static DemangleCallback pg_demangle;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// IMPLEMENTATION
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////
/// LOADED MODULES

static void addModule(const char* p_cBase, size_t lSize, const wchar_t* p_wcPath, size_t lPathLength)
{
  size_t lIndex = 0;

  while (lIndex < g_lLoadedModules && g_arrLoadedModules[lIndex].p_cBase != p_cBase)
  {
    ++lIndex;
  }

  if (lIndex == MAX_LOADED_MODULES)
  {
    return;
  }

  LoadedModule* p_module = &g_arrLoadedModules[lIndex];
  g_lLoadedModules       = lIndex == g_lLoadedModules ? lIndex + 1 : g_lLoadedModules;
  *p_module              = (LoadedModule){.p_cBase = p_cBase, .lSize = lSize};

  for (size_t l = 0; l < lPathLength && l + 1 < sizeof(p_module->p_wcPath) / sizeof(wchar_t); ++l)
  {
    p_module->p_wcPath[l] = p_wcPath[l];
  }
}

static const LoadedModule* moduleOf(const void* p_address)
{
  if (!g_bTracking)
  {
    g_lLoadedModules = 0;
    gmFunctionLoaderForEachModule(addModule);
  }

  for (size_t l = 0; l < g_lLoadedModules; ++l)
  {
    if ((uint64_t)p_address - (uint64_t)g_arrLoadedModules[l].p_cBase < g_arrLoadedModules[l].lSize)
    {
      return &g_arrLoadedModules[l];
    }
  }

  return nullptr;
}

static const wchar_t* fileName(const LoadedModule* p_module)
{
  const wchar_t* p_wcName = p_module->p_wcPath;

  for (const wchar_t* p_wc = p_wcName; *p_wc; ++p_wc)
  {
    p_wcName = *p_wc == L'\\' ? p_wc + 1 : p_wcName;
  }

  return p_wcName;
}

/**
 * Finds the demangler of libstdc++.
 */
static DemangleCallback findDemangler()
{
  for (size_t l = 0; l < g_lLoadedModules; ++l)
  {
    const wchar_t* p_wcName = fileName(&g_arrLoadedModules[l]);
    size_t lEqual           = 0;

    // Module names are not case sensitive
    while (lEqual < sizeof(LIBSTDCPP_MODULENAME) && (p_wcName[lEqual] == LIBSTDCPP_MODULENAME[lEqual] ||
                                                     (p_wcName[lEqual] | 0x20) == LIBSTDCPP_MODULENAME[lEqual]))
    {
      ++lEqual;
    }

    if (lEqual == sizeof(LIBSTDCPP_MODULENAME))
    {
      return gmFunctionLoaderFindAt(LIBSTDCPP_DEMANGLE, g_arrLoadedModules[l].p_cBase);
    }
  }

  return nullptr;
}

///////////////////////
/// TEXT

/**
 * Appends lLength bytes. Has the signature of the demangler output callback.
 */
static void appendBytes(const char* p_cText, size_t lLength, void* p_opaque)
{
  TextOutput* p_output = p_opaque;

  for (size_t l = 0; l < lLength && p_output->lLeft; ++l, --p_output->lLeft)
  {
    *p_output->p_cPosition++ = p_cText[l];
  }
}

static void appendText(TextOutput* p_output, const char* p_cText)
{
  for (; *p_cText && p_output->lLeft; --p_output->lLeft)
  {
    *p_output->p_cPosition++ = *p_cText++;
  }
}

/**
 * Stores a function name in p_location, demangled if possible.
 */
static void setFunction(gmSourceLocation* p_location, const char* p_cName, uint64_t uiFunctionOffset)
{
  if (!pg_demangle)
  {
    pg_demangle = findDemangler();
  }

  size_t lLength = 0;

  while (lLength < MAX_DEMANGLE_LENGTH && p_cName[lLength])
  {
    ++lLength;
  }

  TextOutput output = {p_location->p_cFunctionBuffer, sizeof(p_location->p_cFunctionBuffer) - 1};

  if (p_cName[0] != '_' || p_cName[1] != 'Z' || lLength == MAX_DEMANGLE_LENGTH || !pg_demangle ||
      pg_demangle(p_cName, appendBytes, &output))
  {
    output = (TextOutput){p_location->p_cFunctionBuffer, sizeof(p_location->p_cFunctionBuffer) - 1};
    appendText(&output, p_cName);
  }

  *output.p_cPosition          = 0;
  p_location->p_cFunctionName  = p_location->p_cFunctionBuffer;
  p_location->uiFunctionOffset = uiFunctionOffset;
}

/**
 * Stores a source line in p_location.
 *
 * @param p_cDirectory Put in front of p_cName if that is a relative path. May be nullptr.
 */
static void setSource(gmSourceLocation* p_location, const char* p_cDirectory, const char* p_cName, uint32_t uiLine)
{
  const bool bAbsolute = p_cName[0] == '/' || p_cName[0] == '\\' || (p_cName[0] && p_cName[1] == ':');
  TextOutput output    = {p_location->p_cSourceFileBuffer, sizeof(p_location->p_cSourceFileBuffer) - 1};

  if (p_cDirectory && !bAbsolute)
  {
    appendText(&output, p_cDirectory);
    appendText(&output, "/");
  }

  appendText(&output, p_cName);
  *output.p_cPosition       = 0;
  p_location->p_cSourceFile = p_location->p_cSourceFileBuffer;
  p_location->uiLine        = uiLine;
}

///////////////////////
/// LOOKUP

/**
 * Returns the entry of a loaded module, and opens the module file on the first lookup in it.
 *
 * @return nullptr if g_arrModules is full.
 */
static DebugModule* findModule(const LoadedModule* p_loaded)
{
  const char* p_cBase          = p_loaded->p_cBase;
  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);

  for (size_t l = 0; l < g_lModules; ++l)
  {
    DebugModule* p_module = &g_arrModules[l];

    if (p_module->p_cBase == p_cBase && p_module->uiTimeStamp == p_nt->FileHeader.TimeDateStamp &&
        p_module->uiImageSize == p_nt->OptionalHeader.SizeOfImage)
    {
      return p_module;
    }
  }

  if (g_lModules == MAX_MODULES)
  {
    return nullptr;
  }

  DebugModule* p_module = &g_arrModules[g_lModules++];
  *p_module             = (DebugModule){
      .p_cBase     = p_cBase,
      .uiTimeStamp = p_nt->FileHeader.TimeDateStamp,
      .uiImageSize = p_nt->OptionalHeader.SizeOfImage,
      .p_dwarf     = gmDwarfSupportOpen(p_cBase, p_loaded->p_wcPath),
  };
  return p_module;
}

/**
 * Returns the name of the export at or before uiRva, the only names system DLLs and stripped modules have.
 */
static const char* lookupExport(const char* p_cBase, uint32_t uiRva, uint32_t* p_uiExportRva)
{
  // lld (Chromium, CEF) does not align the export directory and its arrays, so every image read must go through memcpy
  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);
  IMAGE_DATA_DIRECTORY directory;
  memcpy(&directory, &p_nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT], sizeof(directory));

  if (p_nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT || !directory.VirtualAddress)
  {
    return nullptr;
  }

  IMAGE_EXPORT_DIRECTORY exports;
  memcpy(&exports, p_cBase + directory.VirtualAddress, sizeof(exports));
  const char* p_cName = nullptr;
  uint32_t uiBest     = 0;

  for (uint32_t ui = 0; ui < exports.NumberOfNames; ++ui)
  {
    uint16_t iOrdinal;
    uint32_t uiFunction = 0;
    memcpy(&iOrdinal, p_cBase + exports.AddressOfNameOrdinals + ui * sizeof(uint16_t), sizeof(iOrdinal));

    if (iOrdinal < exports.NumberOfFunctions)
    {
      memcpy(&uiFunction, p_cBase + exports.AddressOfFunctions + iOrdinal * sizeof(uint32_t), sizeof(uiFunction));
    }

    // Forwarded exports point into the export directory.
    if (!uiFunction || uiFunction > uiRva || uiFunction <= uiBest ||
        (uiFunction >= directory.VirtualAddress && uiFunction < directory.VirtualAddress + directory.Size))
    {
      continue;
    }

    uint32_t uiNameRva;
    memcpy(&uiNameRva, p_cBase + exports.AddressOfNames + ui * sizeof(uint32_t), sizeof(uiNameRva));
    uiBest  = uiFunction;
    p_cName = p_cBase + uiNameRva;
  }

  *p_uiExportRva = uiBest;
  return p_cName;
}

/**
 * Fill in address, function and source line.
 */
static void lookupInModule(DebugModule* p_module, const LoadedModule* p_loaded, const void* p_address, bool bIsReturn,
                           gmSourceLocation* p_location)
{
  const uint64_t uiOffset  = (uint64_t)((const char*)p_address - p_loaded->p_cBase);
  const uint32_t uiRva     = (uint32_t)(uiOffset - (bIsReturn ? 1 : 0));
  const char* p_cDirectory = nullptr;
  const char* p_cFile      = nullptr;
  const char* p_cName      = nullptr;
  uint32_t uiLine          = 0;
  uint32_t uiStartRva      = 0;

  p_location->uiVirtualAddress = uiOffset;

  if (p_module->p_dwarf)
  {
    p_location->uiVirtualAddress += gmDwarfSupportImageBase(p_module->p_dwarf);
    p_cFile                       = gmDwarfSupportFindLine(p_module->p_dwarf, uiRva, &p_cDirectory, &uiLine);
    p_cName                       = gmDwarfSupportFindFunction(p_module->p_dwarf, uiRva, &uiStartRva);
  }

  if ((!p_cFile || !p_cName) && !p_module->bPdbOpened)
  {
    p_module->p_pdb      = gmPdbSupportOpen(p_loaded->p_cBase, p_loaded->p_wcPath);
    p_module->bPdbOpened = true;
  }

  if (!p_cFile && p_module->p_pdb)
  {
    p_cFile = gmPdbSupportFindLine(p_module->p_pdb, uiRva, &uiLine);
  }

  if (!p_cName && p_module->p_pdb)
  {
    p_cName = gmPdbSupportFindFunction(p_module->p_pdb, uiRva, &uiStartRva);
  }

  if (!p_cName)
  {
    p_cName = lookupExport(p_loaded->p_cBase, uiRva, &uiStartRva);
  }

  if (p_cFile)
  {
    setSource(p_location, p_cDirectory, p_cFile, uiLine);
  }

  if (p_cName)
  {
    setFunction(p_location, p_cName, uiOffset - uiStartRva);
  }
}

bool gmDebugInfoLookupAddress(const void* p_address, bool bIsReturn, gmSourceLocation* p_location)
{
  *p_location = (gmSourceLocation){0};
  gmAcquireSRWLockExclusive(&g_debugInfoLock);
  const LoadedModule* p_loaded = moduleOf(p_address);
  DebugModule* p_module        = p_loaded ? findModule(p_loaded) : nullptr;

  if (p_module)
  {
    const wchar_t* p_wcName = fileName(p_loaded);

    for (size_t l = 0; l + 1 < sizeof(p_location->p_wcModuleBuffer) / sizeof(wchar_t) && p_wcName[l]; ++l)
    {
      p_location->p_wcModuleBuffer[l] = p_wcName[l];
    }

    p_location->p_wcModule = p_location->p_wcModuleBuffer;
    lookupInModule(p_module, p_loaded, p_address, bIsReturn, p_location);
  }

  gmReleaseSRWLockExclusive(&g_debugInfoLock);
  return p_module;
}

///////////////////////
/// RELEASE

/**
 * gmDebugInfoRelease for callers that hold the lock.
 */
static void closeFiles()
{
  for (size_t l = 0; l < g_lModules; ++l)
  {
    if (g_arrModules[l].p_dwarf)
    {
      gmDwarfSupportClose(g_arrModules[l].p_dwarf);
    }

    if (g_arrModules[l].p_pdb)
    {
      gmPdbSupportClose(g_arrModules[l].p_pdb);
    }
  }

  g_lModules  = 0;
  pg_demangle = nullptr;
}

void gmDebugInfoRelease()
{
  gmAcquireSRWLockExclusive(&g_debugInfoLock);
  closeFiles();
  gmReleaseSRWLockExclusive(&g_debugInfoLock);
}

void gmDebugInfoRecover()
{
  if (gmTryAcquireSRWLockExclusive(&g_debugInfoLock))
  {
    gmReleaseSRWLockExclusive(&g_debugInfoLock);
    return;
  }

  g_debugInfoLock = (SRWLOCK)SRWLOCK_INIT;
  g_lModules      = 0;
  pg_demangle     = nullptr;
}

/**
 * Called by the loader when a module is loaded or unloaded.
 * On unload the DllMain function has already run, but the module is still mapped.
 */
static VOID CALLBACK onDllNotification(ULONG uiReason, const DllNotificationData* p_data, PVOID p_context)
{
  (void)p_context;

  if (uiReason != DLL_LOADED)
  {
    pg_onUnload(p_data->p_cBase, p_data->uiSizeOfImage);
  }

  gmAcquireSRWLockExclusive(&g_debugInfoLock);

  if (uiReason == DLL_LOADED)
  {
    addModule(p_data->p_cBase, p_data->uiSizeOfImage, p_data->p_fullDllName->Buffer,
              p_data->p_fullDllName->Length / sizeof(WCHAR));
  }
  else
  {
    closeFiles(); // another thread may have looked up an address in the module after pg_onUnload

    for (size_t l = 0; l < g_lLoadedModules; ++l)
    {
      if (g_arrLoadedModules[l].p_cBase == p_data->p_cBase)
      {
        g_arrLoadedModules[l] = g_arrLoadedModules[--g_lLoadedModules];
        break;
      }
    }
  }

  gmReleaseSRWLockExclusive(&g_debugInfoLock);
}

bool gmDebugInfoUseModuleTracking(void (*p_onUnload)(const char* p_cBase, size_t lSize))
{
  pg_onUnload = p_onUnload;

  if (!gmLdrRegisterDllNotification((void*)onDllNotification))
  {
    return false;
  }

  gmAcquireSRWLockExclusive(&g_debugInfoLock);
  gmFunctionLoaderForEachModule(addModule);
  g_bTracking = true;
  gmReleaseSRWLockExclusive(&g_debugInfoLock);
  return true;
}
