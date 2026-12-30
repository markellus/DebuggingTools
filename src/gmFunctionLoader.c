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
 * gmFunctionLoader.c - Loading required system functions through PE parsing
 *
 * This parses the PEB of loaded libraries.
 *
 * https://dev.to/wireless90/exploring-the-export-table-windows-pe-internals-4l47
 */

#include "gmFunctionLoader.h"
#include "gmCompilerSupport.h"
#include "gmOSInterface.h"

// OS
#include <windows.h>
#include <winternl.h>

// STD
#include <stddef.h>
#include <stdint.h>

/**
 * Maximum number of forwarded exports that are followed for one lookup.
 * TODO: Check if it is worth to change this value
 */
constexpr uint32_t MAX_FORWARD_DEPTH = 4;

static void* findExport(const char* p_cModule, size_t lModuleLength, const char* p_cName, uint32_t uiDepth);

/**
 * Simple string equal function. For internal use only
 */
static bool isEqual(const char* p_cA, const char* p_cB)
{
  while (*p_cA && *p_cA == *p_cB)
  {
    ++p_cA;
    ++p_cB;
  }

  return *p_cA == *p_cB;
}

/**
 * Simple string tolower function. For internal use only
 */
static char toLower(char c)
{
  return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

/**
 * Checks if the DLL name of an export directory (e.g. "KERNEL32.dll") matches a forwarder module name (e.g.
 * "kernel32").
 */
static bool isModuleName(const char* p_cDllName, const char* p_cModule, size_t lModuleLength)
{
  for (size_t l = 0; l < lModuleLength; ++l)
  {
    if (toLower(p_cDllName[l]) != toLower(p_cModule[l]))
    {
      return false;
    }
  }

  return p_cDllName[lModuleLength] == '.' || !p_cDllName[lModuleLength];
}

/**
 * The export data directory contains the table with the exported functions.
 */
static const IMAGE_DATA_DIRECTORY* getExportDataDirectory(const char* p_cBase)
{
  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);

  if (p_nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXPORT ||
      !p_nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress)
  {
    return nullptr;
  }

  return &p_nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
}

/**
 * Resolves a forwarder string of the form "MODULE.Function".
 *
 * Windows has some strange forwarding concepts whith a bunch of "fake" libraries
 * that are just redirecting to other libraries. I guess this is Microsofts way
 * of doing backwards compatibility.
 */
static void* resolveForwarder(const char* p_cForwarder, uint32_t uiDepth)
{
  const char* p_cDot = nullptr;

  for (const char* p_c = p_cForwarder; *p_c; ++p_c)
  {
    if (*p_c == '.')
    {
      p_cDot = p_c;
    }
  }

  if (!uiDepth || !p_cDot || p_cDot[1] == '#')
  {
    return nullptr;
  }

  void* p_function = findExport(p_cForwarder, (size_t)(p_cDot - p_cForwarder), p_cDot + 1, uiDepth - 1);
  return p_function ? p_function : findExport(nullptr, 0, p_cDot + 1, uiDepth - 1);
}

/**
 * Try to find the given function p_cName with a maximum of uiDepth forwards.
 */
static void* findInModule(const char* p_cBase, const IMAGE_DATA_DIRECTORY* p_directory, const char* p_cName,
                          uint32_t uiDepth)
{
  const IMAGE_EXPORT_DIRECTORY* p_exports = (const IMAGE_EXPORT_DIRECTORY*)(p_cBase + p_directory->VirtualAddress);
  const DWORD* p_uiNames                  = (const DWORD*)(p_cBase + p_exports->AddressOfNames);
  const WORD* p_iOrdinals                 = (const WORD*)(p_cBase + p_exports->AddressOfNameOrdinals);
  const DWORD* p_uiFunctions              = (const DWORD*)(p_cBase + p_exports->AddressOfFunctions);

  for (DWORD ui = 0; ui < p_exports->NumberOfNames; ++ui)
  {
    if (!isEqual(p_cBase + p_uiNames[ui], p_cName))
    {
      continue;
    }

    const DWORD uiRva = p_uiFunctions[p_iOrdinals[ui]];

    // An address inside the export directory is not code
    if (uiRva >= p_directory->VirtualAddress && uiRva < p_directory->VirtualAddress + p_directory->Size)
    {
      return resolveForwarder(p_cBase + uiRva, uiDepth);
    }

    return (void*)(p_cBase + uiRva);
  }

  return nullptr;
}

/**
 * Try to find the given function p_cName in the module p_cModule with a maximum of uiDepth forwards.
 * If p_cModule is nullptr, search all loaded modules.
 */
static void* findExport(const char* p_cModule, size_t lModuleLength, const char* p_cName, uint32_t uiDepth)
{
  const LIST_ENTRY* p_head = &NtCurrentTeb()->ProcessEnvironmentBlock->Ldr->InMemoryOrderModuleList;

  for (const LIST_ENTRY* p_link = p_head->Flink; p_link != p_head; p_link = p_link->Flink)
  {
    const char* p_cBase = CONTAINING_RECORD(p_link, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks)->DllBase;
    const IMAGE_DATA_DIRECTORY* p_directory = getExportDataDirectory(p_cBase);

    if (!p_directory)
    {
      continue;
    }

    if (p_cModule)
    {
      const IMAGE_EXPORT_DIRECTORY* p_exports = (const IMAGE_EXPORT_DIRECTORY*)(p_cBase + p_directory->VirtualAddress);

      if (!isModuleName(p_cBase + p_exports->Name, p_cModule, lModuleLength))
      {
        continue;
      }
    }

    void* p_function = findInModule(p_cBase, p_directory, p_cName, uiDepth);

    if (p_function)
    {
      return p_function;
    }
  }

  return nullptr;
}

/**
 * Check if the file name at the end of a full module path matches p_cName.
 * THis is case insensitive because some import tables are all over the place.
 */
static bool isFileName(const UNICODE_STRING* p_path, const char* p_cName)
{
  const size_t lLength = p_path->Length / sizeof(WCHAR);
  size_t lStart        = lLength;

  while (lStart && p_path->Buffer[lStart - 1] != L'\\')
  {
    --lStart;
  }

  for (size_t l = lStart; l < lLength; ++l, ++p_cName)
  {
    if (!*p_cName || p_path->Buffer[l] > 0x7F || toLower((char)p_path->Buffer[l]) != toLower(*p_cName))
    {
      return false;
    }
  }

  return !*p_cName;
}

/**
 * Return the base address of the loaded module with the given file name, or nullptr if it is not loaded.
 */
static char* findModuleBase(const char* p_cModule)
{
  const LIST_ENTRY* p_head = &NtCurrentTeb()->ProcessEnvironmentBlock->Ldr->InMemoryOrderModuleList;

  for (const LIST_ENTRY* p_link = p_head->Flink; p_link != p_head; p_link = p_link->Flink)
  {
    const LDR_DATA_TABLE_ENTRY* p_entry = CONTAINING_RECORD(p_link, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);

    if (isFileName(&p_entry->FullDllName, p_cModule))
    {
      return p_entry->DllBase;
    }
  }

  return nullptr;
}

void* gmFunctionLoaderFind(const char* p_cName, const char* p_cModule)
{
  if (!p_cModule)
  {
    return findExport(nullptr, 0, p_cName, MAX_FORWARD_DEPTH);
  }
  else
  {
    const char* p_cBase = findModuleBase(p_cModule);
    return p_cBase ? gmFunctionLoaderFindAt(p_cName, p_cBase) : nullptr;
  }
}

void* gmFunctionLoaderFindAt(const char* p_cName, const char* p_cBase)
{
  const IMAGE_DATA_DIRECTORY* p_directory = getExportDataDirectory(p_cBase);
  return p_directory ? findInModule(p_cBase, p_directory, p_cName, MAX_FORWARD_DEPTH) : nullptr;
}

uint32_t gmFunctionLoaderPatch(const char* p_cModule, const void* p_target, void* p_hook)
{
  char* p_cBase = findModuleBase(p_cModule);

  if (!p_cBase || !p_target)
  {
    return 0;
  }

  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);

  if (p_nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_IMPORT)
  {
    return 0;
  }

  uint32_t uiVirtualAddress = p_nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;

  if (!uiVirtualAddress)
  {
    return 0;
  }

  uint32_t uiPatched = 0;

  for (const IMAGE_IMPORT_DESCRIPTOR* p_descriptor = (const IMAGE_IMPORT_DESCRIPTOR*)(p_cBase + uiVirtualAddress);
       p_descriptor->Name; ++p_descriptor)
  {
    for (IMAGE_THUNK_DATA* p_thunk = (IMAGE_THUNK_DATA*)(p_cBase + p_descriptor->FirstThunk); p_thunk->u1.Function;
         ++p_thunk)
    {
      if ((const void*)p_thunk->u1.Function != p_target)
      {
        continue;
      }

      // The import address table is usually read-only after loading
      uint32_t uiProtect = 0;

      if (!gmVirtualProtect(&p_thunk->u1.Function, sizeof(p_thunk->u1.Function), PROTECTMODE_PAGE_READWRITE,
                            &uiProtect))
      {
        continue;
      }

      p_thunk->u1.Function = (ULONG_PTR)p_hook;
      gmVirtualProtect(&p_thunk->u1.Function, sizeof(p_thunk->u1.Function), uiProtect, &uiProtect);
      ++uiPatched;
    }
  }

  return uiPatched;
}

/**
 * Overwrite the first FUNCTION_START_SIZE bytes of a function, which are usually read-only.
 */
static bool writeFunctionStart(void* p_function, const void* p_code)
{
  uint32_t uiProtect = 0;

  if (!gmVirtualProtect(p_function, FUNCTION_START_SIZE, PROTECTMODE_PAGE_EXECUTE_READWRITE, &uiProtect))
  {
    return false;
  }

  memcpy(p_function, p_code, FUNCTION_START_SIZE);
  gmVirtualProtect(p_function, FUNCTION_START_SIZE, uiProtect, &uiProtect);
  return true;
}

bool gmFunctionLoaderRedirect(void* p_function, void* p_hook, void* p_original)
{
  if (!p_function)
  {
    return false;
  }

  if (p_original)
  {
    memcpy(p_original, p_function, FUNCTION_START_SIZE);
  }

  // jmp [rip + 0] + the address of p_hhok
  uint8_t p_iJump[FUNCTION_START_SIZE] = {0xFF, 0x25};
  memcpy(p_iJump + 6, &p_hook, sizeof(p_hook));

  return writeFunctionStart(p_function, p_iJump);
}

void gmFunctionLoaderRestore(void* p_function, const void* p_original)
{
  writeFunctionStart(p_function, p_original);
}

void gmFunctionLoaderForEachModule(void (*p_callback)(const char*, size_t, const wchar_t*, size_t))
{
  const LIST_ENTRY* p_head = &NtCurrentTeb()->ProcessEnvironmentBlock->Ldr->InMemoryOrderModuleList;

  for (const LIST_ENTRY* p_link = p_head->Flink; p_link != p_head; p_link = p_link->Flink)
  {
    const LDR_DATA_TABLE_ENTRY* p_entry = CONTAINING_RECORD(p_link, LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks);
    const char* p_cBase                 = p_entry->DllBase;
    const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);

    p_callback(p_cBase, p_nt->OptionalHeader.SizeOfImage, p_entry->FullDllName.Buffer,
               p_entry->FullDllName.Length / sizeof(WCHAR));
  }
}
