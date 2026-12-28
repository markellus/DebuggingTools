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
 * gmDwarfSupport.c - Support for the DWARF debug sections in PE files
 *
 * Reads the module file from disk via a read-only mapping.
 *
 * https://dwarfstd.org/doc/DWARF5.pdf chapter 6.2
 */

#include "gmDwarfSupport.h"

#include "gmBinaryReader.h"
#include "gmCompilerSupport.h"
#include "gmDebugSupportCommon.h"
#include "gmOSInterface.h"

// OS
#include <windows.h>

// STD
#include <stddef.h>
#include <stdint.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// DEFINITIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

constexpr const char FILESECTION_DEBUGLINES[]         = ".debug_line";
constexpr const char FILESECTION_DEBUGLINES_STRINGS[] = ".debug_line_str";
constexpr const char FILESECTION_DEBUGSTRINGS[]       = ".debug_str";

/**
 * Number of modules that can be looked up until the next gmDwarfSupportRelease.
 */
constexpr size_t MAX_MODULES = 512;

/**
 * Maximum number of fields of a DWARF 5 directory or file entry.
 */
constexpr uint32_t MAX_FORMAT_FIELDS = 16;

// DWARF constants, DWARF 5 chapter 7

constexpr uint8_t DW_FORM_DATA2     = 0x05;
constexpr uint8_t DW_FORM_DATA4     = 0x06;
constexpr uint8_t DW_FORM_DATA8     = 0x07;
constexpr uint8_t DW_FORM_STRING    = 0x08;
constexpr uint8_t DW_FORM_BLOCK     = 0x09;
constexpr uint8_t DW_FORM_DATA1     = 0x0b;
constexpr uint8_t DW_FORM_STRP      = 0x0e;
constexpr uint8_t DW_FORM_UDATA     = 0x0f;
constexpr uint8_t DW_FORM_DATA16    = 0x1e;
constexpr uint8_t DW_FORM_LINE_STRP = 0x1f;

constexpr uint64_t DW_LNCT_PATH           = 1;
constexpr uint64_t DW_LCT_DIRECTORY_INDEX = 2;

constexpr uint8_t DW_LNS_COPY             = 1;
constexpr uint8_t DW_LNS_ADVANCE_PC       = 2;
constexpr uint8_t DW_LNS_ADVANCE_LINE     = 3;
constexpr uint8_t DW_LNS_SET_FILE         = 4;
constexpr uint8_t DW_LNS_CONST_ADD_PC     = 8;
constexpr uint8_t DW_LNS_FIXED_ADVANCE_PC = 9;

constexpr uint64_t DW_LNE_END_SEQUENCE = 1;
constexpr uint64_t DW_LNE_SET_ADDRESS  = 2;

constexpr uint8_t SHIFT_1 = 0x7f;
constexpr uint8_t SHIFT_2 = 0x80;
constexpr uint8_t SHIFT_3 = 0x40;

static_assert(sizeof(IMAGE_SYMBOL) == IMAGE_SIZEOF_SYMBOL, "COFF symbol records are indexed as an array");

/**
 * A function of the COFF symbol table.
 */
typedef struct
{
  uint32_t uiRva;

  /**
   * Index into the COFF symbol table
   */
  uint32_t uiIndex;
} FunctionSymbol;

/**
 * A source file of a line program. Both point into the mapped file.
 */
typedef struct
{
  /**
   * nullptr if the file name is relative to the compilation directory, which only .debug_info knows
   */
  const char* p_cDirectory;
  const char* p_cName;
} SourceFile;

/**
 * Format of the DWARF 5 directory and file entries
 */
typedef struct
{
  uint32_t uiFields;
  uint64_t p_arrType[MAX_FORMAT_FIELDS];
  uint64_t p_arrForm[MAX_FORMAT_FIELDS];
} EntryFormat;

/**
 * Line Context
 */
typedef struct
{
  bool bOffset64;
  gmBinaryData lineStrings;
  gmBinaryData strings;

  /**
   * Image base the module was linked for
   */
  uint64_t uiImageBase;
} LineContext;

typedef struct
{
  const char* p_cBase;

  /**
   * Time stamp and size of the loaded image.
   * A different DLL loaded later at the same address must have its own entry.
   */
  uint32_t uiTimeStamp;
  uint32_t uiImageSize;

  /**
   * The mapped module file, unmapped by gmDwarfSupportRelease
   */
  gmBinaryData file;

  /**
   * Image base the module was linked for
   */
  uint64_t uiImageBase;

  /**
   * Sorted by RVA, in the same block as p_files. uiFile is an index into p_files.
   */
  gmLineRow* p_rows;
  size_t lRows;

  SourceFile* p_files;
  size_t lFiles;

  /**
   * Sorted by RVA
   */
  FunctionSymbol* p_symbols;
  size_t lSymbols;

  /**
   * In the mapped file
   */
  const IMAGE_SYMBOL* p_symbolTable;

  /**
   * The COFF string table. It holds symbol and section names longer than 8 chars.
   */
  gmBinaryData symbolNames;
} ModuleInfo;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// VARIABLES
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static ModuleInfo g_arrModules[MAX_MODULES];
static size_t g_lModules;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// IMPLEMENTATION
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////
/// LEB128 NUMBERS

static uint64_t readUleb(gmBinaryCursor* p_cursor)
{
  uint64_t uiValue = 0;

  for (uint32_t uiShift = 0;; uiShift += 7)
  {
    if (!gmBinaryReaderHas(p_cursor, 1))
    {
      return 0;
    }

    const uint8_t uiByte = *p_cursor->p_position++;

    if (uiShift < 64)
    {
      uiValue |= (uint64_t)(uiByte & SHIFT_1) << uiShift;
    }

    if (!(uiByte & SHIFT_2))
    {
      return uiValue;
    }
  }
}

static int64_t readSleb(gmBinaryCursor* p_cursor)
{
  uint64_t uiValue = 0;
  uint32_t uiShift = 0;
  uint8_t uiByte;

  do
  {
    if (!gmBinaryReaderHas(p_cursor, 1))
    {
      return 0;
    }

    uiByte = *p_cursor->p_position++;

    if (uiShift < 64)
    {
      uiValue |= (uint64_t)(uiByte & SHIFT_1) << uiShift;
    }

    uiShift += 7;
  }
  while (uiByte & SHIFT_2);

  if (uiShift < 64 && (uiByte & SHIFT_3))
  {
    uiValue |= ~0ull << uiShift;
  }

  return (int64_t)uiValue;
}

///////////////////////
/// DWARF LINE PROGRAMS

/**
 * Reads one field of a DWARF 5 directory or file entry. Returns false on an unsupported form.
 */
static bool readForm(gmBinaryCursor* p_cursor, const LineContext* p_context, uint64_t uiForm, const char** pp_cString,
                     uint64_t* p_uiNumber)
{
  *pp_cString = nullptr;
  *p_uiNumber = 0;

  switch (uiForm)
  {
  case DW_FORM_STRING:
    *pp_cString = gmBinaryReaderString(p_cursor);
    break;
  case DW_FORM_LINE_STRP:
    *pp_cString =
        gmBinaryReaderStringAt(p_context->lineStrings, gmBinaryReaderFixed(p_cursor, p_context->bOffset64 ? 8 : 4));
    break;
  case DW_FORM_STRP:
    *pp_cString =
        gmBinaryReaderStringAt(p_context->strings, gmBinaryReaderFixed(p_cursor, p_context->bOffset64 ? 8 : 4));
    break;
  case DW_FORM_DATA1:
    *p_uiNumber = gmBinaryReaderFixed(p_cursor, 1);
    break;
  case DW_FORM_DATA2:
    *p_uiNumber = gmBinaryReaderFixed(p_cursor, 2);
    break;
  case DW_FORM_DATA4:
    *p_uiNumber = gmBinaryReaderFixed(p_cursor, 4);
    break;
  case DW_FORM_DATA8:
    *p_uiNumber = gmBinaryReaderFixed(p_cursor, 8);
    break;
  case DW_FORM_UDATA:
    *p_uiNumber = readUleb(p_cursor);
    break;
  case DW_FORM_DATA16: // MD5
    gmBinaryReaderAdvance(p_cursor, 16);
    break;
  case DW_FORM_BLOCK:
    gmBinaryReaderAdvance(p_cursor, readUleb(p_cursor));
    break;
  default:
    p_cursor->bBad = true; // the size of the field is unknown -> We can not read anything after it
  }

  return !p_cursor->bBad;
}

static bool readFormat(gmBinaryCursor* p_cursor, EntryFormat* p_format)
{
  p_format->uiFields = (uint32_t)gmBinaryReaderFixed(p_cursor, 1);

  if (p_format->uiFields > MAX_FORMAT_FIELDS)
  {
    return false;
  }

  for (uint32_t ui = 0; ui < p_format->uiFields; ++ui)
  {
    p_format->p_arrType[ui] = readUleb(p_cursor);
    p_format->p_arrForm[ui] = readUleb(p_cursor);
  }

  return !p_cursor->bBad;
}

/**
 * Reads one DWARF 5 directory or file entry.
 */
static bool readEntry(gmBinaryCursor* p_cursor, const LineContext* p_context, const EntryFormat* p_format,
                      const char** pp_cPath, uint64_t* p_uiDirectory)
{
  *pp_cPath      = nullptr;
  *p_uiDirectory = 0;

  for (uint32_t ui = 0; ui < p_format->uiFields; ++ui)
  {
    const char* p_cString;
    uint64_t uiNumber;

    if (!readForm(p_cursor, p_context, p_format->p_arrForm[ui], &p_cString, &uiNumber))
    {
      return false;
    }

    if (p_format->p_arrType[ui] == DW_LNCT_PATH)
    {
      *pp_cPath = p_cString;
    }
    else if (p_format->p_arrType[ui] == DW_LCT_DIRECTORY_INDEX)
    {
      *p_uiDirectory = uiNumber;
    }
  }

  return true;
}

/**
 * Returns directory uiIndex of a unit by scanning the directory table again.
 * Before DWARF 5, index 0 is the compilation directory.
 */
static const char* directoryAt(gmBinaryCursor directories, const LineContext* p_context, uint64_t uiVersion,
                               const EntryFormat* p_format, uint64_t uiCount, uint64_t uiIndex)
{
  if (uiVersion < 5 && uiIndex-- == 0)
  {
    return nullptr;
  }

  for (uint64_t ui = 0;; ++ui)
  {
    const char* p_cPath;
    uint64_t uiUnused;

    if (uiVersion >= 5)
    {
      if (ui >= uiCount || !readEntry(&directories, p_context, p_format, &p_cPath, &uiUnused))
      {
        return nullptr;
      }
    }
    else if (!(p_cPath = gmBinaryReaderString(&directories)) || !*p_cPath)
    {
      return nullptr;
    }

    if (ui == uiIndex)
    {
      return p_cPath;
    }
  }
}

/**
 * Run every line program in .debug_line. When p_rows and p_files are nullptr the entries are only counted.
 */
static void parseLinePrograms(gmBinaryData line, const LineContext* p_baseContext, gmLineRow* p_rows, size_t* p_lRows,
                              SourceFile* p_files, size_t* p_lFiles)
{
  gmBinaryCursor section = gmBinaryReaderStart(line);

  while (section.p_position < section.p_end)
  {
    LineContext context = *p_baseContext;
    uint64_t uiLength   = gmBinaryReaderFixed(&section, 4);

    if (uiLength == 0xFFFFFFFF)
    {
      uiLength          = gmBinaryReaderFixed(&section, 8);
      context.bOffset64 = true;
    }

    if (!gmBinaryReaderHas(&section, uiLength))
    {
      return;
    }

    gmBinaryCursor unit  = {section.p_position, section.p_position + uiLength, false};
    section.p_position  += uiLength;

    const uint64_t uiVersion = gmBinaryReaderFixed(&unit, 2);

    if (uiVersion < 2 || uiVersion > 5)
    {
      continue;
    }

    if (uiVersion >= 5)
    {
      gmBinaryReaderFixed(&unit, 2); // address_size, segment_selector_size
    }

    const uint64_t uiHeaderLength = gmBinaryReaderFixed(&unit, context.bOffset64 ? 8 : 4);

    if (!gmBinaryReaderHas(&unit, uiHeaderLength))
    {
      continue;
    }

    gmBinaryCursor program          = {unit.p_position + uiHeaderLength, unit.p_end, false};
    const uint32_t uiMinInstruction = (uint32_t)gmBinaryReaderFixed(&unit, 1);

    if (uiVersion >= 4)
    {
      gmBinaryReaderFixed(&unit, 1); // maximum_operations_per_instruction, VLIW only
    }

    gmBinaryReaderFixed(&unit, 1); // default_is_stmt
    const int32_t iLineBase             = (int8_t)gmBinaryReaderFixed(&unit, 1);
    const uint32_t uiLineRange          = (uint32_t)gmBinaryReaderFixed(&unit, 1);
    const uint32_t uiOpcodeBase         = (uint32_t)gmBinaryReaderFixed(&unit, 1);
    const uint8_t* p_arrStandardLengths = unit.p_position; // argument count of each standard opcode

    if (!uiLineRange || !uiOpcodeBase || !gmBinaryReaderHas(&unit, uiOpcodeBase - 1))
    {
      continue;
    }

    unit.p_position += uiOpcodeBase - 1;

    // Directory and file tables
    const size_t lFirstFile     = *p_lFiles;
    const uint64_t uiFileBase   = uiVersion >= 5 ? 0 : 1; // the file register is 1-based before DWARF 5
    uint64_t uiUnitFiles        = 0;
    uint64_t uiDirectories      = 0;
    EntryFormat directoryFormat = {0};
    EntryFormat fileFormat      = {0};
    gmBinaryCursor directories  = unit;

    if (uiVersion >= 5)
    {
      if (!readFormat(&unit, &directoryFormat))
      {
        continue;
      }

      uiDirectories = readUleb(&unit);

      // Every entry of a non-empty format uses at least one byte
      if (uiDirectories > (uint64_t)(unit.p_end - unit.p_position))
      {
        continue;
      }

      directories = unit;

      for (uint64_t ui = 0; ui < uiDirectories && !unit.bBad; ++ui)
      {
        const char* p_cPath;
        uint64_t uiDirectory;
        readEntry(&unit, &context, &directoryFormat, &p_cPath, &uiDirectory);
      }

      if (unit.bBad || !readFormat(&unit, &fileFormat))
      {
        continue;
      }

      const uint64_t uiFiles = readUleb(&unit);

      if (uiFiles > (uint64_t)(unit.p_end - unit.p_position))
      {
        continue;
      }

      for (; uiUnitFiles < uiFiles; ++uiUnitFiles)
      {
        const char* p_cPath;
        uint64_t uiDirectory;

        if (!readEntry(&unit, &context, &fileFormat, &p_cPath, &uiDirectory))
        {
          break;
        }

        if (p_files)
        {
          p_files[*p_lFiles] = (SourceFile){
              directoryAt(directories, &context, uiVersion, &directoryFormat, uiDirectories, uiDirectory), p_cPath};
        }

        ++*p_lFiles;
      }
    }
    else
    {
      for (const char* p_cPath; (p_cPath = gmBinaryReaderString(&unit)) && *p_cPath;)
      {
        // include_directories, read by directoryAt
      }

      for (const char* p_cPath; (p_cPath = gmBinaryReaderString(&unit)) && *p_cPath; ++uiUnitFiles)
      {
        const uint64_t uiDirectory = readUleb(&unit);
        readUleb(&unit); // modification time
        readUleb(&unit); // file length

        if (unit.bBad)
        {
          break;
        }

        if (p_files)
        {
          p_files[*p_lFiles] = (SourceFile){
              directoryAt(directories, &context, uiVersion, &directoryFormat, uiDirectories, uiDirectory), p_cPath};
        }

        ++*p_lFiles;
      }
    }

    // Line number state machine
    uint64_t uiAddress         = 0;
    uint64_t uiFile            = 1;
    int64_t iLine              = 1;
    uint64_t uiPreviousAddress = 0;
    bool bHavePrevious         = false;

    while (program.p_position < program.p_end && !program.bBad)
    {
      const uint32_t uiOpcode = (uint32_t)gmBinaryReaderFixed(&program, 1);
      bool bEmit              = false;
      bool bEnd               = false;

      if (uiOpcode >= uiOpcodeBase) // special opcode
      {
        const uint32_t uiAdjusted  = uiOpcode - uiOpcodeBase;
        uiAddress                 += (uiAdjusted / uiLineRange) * uiMinInstruction;
        iLine                     += iLineBase + (int32_t)(uiAdjusted % uiLineRange);
        bEmit                      = true;
      }
      else if (uiOpcode == 0) // extended opcode
      {
        const uint64_t uiExtendedLength = readUleb(&program);

        if (uiExtendedLength && gmBinaryReaderHas(&program, uiExtendedLength))
        {
          gmBinaryCursor extended     = {program.p_position, program.p_position + uiExtendedLength, false};
          program.p_position         += uiExtendedLength;
          const uint64_t uiSubOpcode  = gmBinaryReaderFixed(&extended, 1);

          if (uiSubOpcode == DW_LNE_END_SEQUENCE)
          {
            bEmit = true;
            bEnd  = true;
          }
          else if (uiSubOpcode == DW_LNE_SET_ADDRESS)
          {
            uiAddress = gmBinaryReaderFixed(&extended, uiExtendedLength - 1 > 8 ? 8 : (uint32_t)uiExtendedLength - 1);
          }
        }
      }
      else
      {
        switch (uiOpcode)
        {
        case DW_LNS_COPY:
          bEmit = true;
          break;
        case DW_LNS_ADVANCE_PC:
          uiAddress += readUleb(&program) * uiMinInstruction;
          break;
        case DW_LNS_ADVANCE_LINE:
          iLine += readSleb(&program);
          break;
        case DW_LNS_SET_FILE:
          uiFile = readUleb(&program);
          break;
        case DW_LNS_CONST_ADD_PC:
          uiAddress += ((255 - uiOpcodeBase) / uiLineRange) * uiMinInstruction;
          break;
        case DW_LNS_FIXED_ADVANCE_PC:
          uiAddress += gmBinaryReaderFixed(&program, 2);
          break;
        default: // Skip ULEB args for column, stmt, basic block, prologue/epilogue, isa and unknown
          for (uint32_t ui = 0; ui < p_arrStandardLengths[uiOpcode - 1]; ++ui)
          {
            readUleb(&program);
          }
        }
      }

      if (!bEmit)
      {
        continue;
      }

      // Line 0 is code without a source line
      const bool bValid    = !bEnd && iLine && uiFile >= uiFileBase && uiFile - uiFileBase < uiUnitFiles;
      const uint64_t uiRva = uiAddress - context.uiImageBase;

      // Code that the linker removed has address 0, which is below the image base, so its RVA wraps around
      if (uiRva <= UINT32_MAX)
      {
        if (!bHavePrevious || uiPreviousAddress != uiAddress)
        {
          ++*p_lRows;
        } // else -> the previous row has an empty range

        if (p_rows)
        {
          p_rows[*p_lRows - 1] = (gmLineRow){(uint32_t)uiRva, (uint32_t)iLine,
                                             bValid ? (uint32_t)(lFirstFile + uiFile - uiFileBase) : NO_FILE};
        }
      }

      bHavePrevious     = !bEnd;
      uiPreviousAddress = uiAddress;

      if (bEnd)
      {
        uiAddress = 0;
        uiFile    = 1;
        iLine     = 1;
      }
    }
  }
}

///////////////////////
/// PE FILE

static const IMAGE_NT_HEADERS* fileHeaders(const uint8_t* p_view, size_t lSize)
{
  if (lSize < sizeof(IMAGE_DOS_HEADER))
  {
    return nullptr;
  }

  const LONG iOffset = ((const IMAGE_DOS_HEADER*)p_view)->e_lfanew;

  if (iOffset < 0 || iOffset % 8 || (size_t)iOffset + sizeof(IMAGE_NT_HEADERS) > lSize)
  {
    return nullptr;
  }

  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_view + iOffset);

  if (p_nt->Signature != IMAGE_NT_SIGNATURE || p_nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR_MAGIC ||
      (const uint8_t*)(IMAGE_FIRST_SECTION(p_nt) + p_nt->FileHeader.NumberOfSections) > p_view + lSize)
  {
    return nullptr;
  }

  return p_nt;
}

/**
 * Returns the file data of the section p_cWanted, or an empty section if there is none.
 */
static gmBinaryData fileSection(const uint8_t* p_view, size_t lSize, const IMAGE_NT_HEADERS* p_nt,
                                gmBinaryData symbolNames, const char* p_cWanted)
{
  const IMAGE_SECTION_HEADER* p_sections = IMAGE_FIRST_SECTION(p_nt);

  for (uint32_t ui = 0; ui < p_nt->FileHeader.NumberOfSections; ++ui)
  {
    char p_cName[9] = {0};
    memcpy(p_cName, p_sections[ui].Name, 8);

    // Names longer than 8 chars are saved as an "/<offset>" into the COFF string table
    uint64_t uiOffset = 0;

    for (const char* p_cDigit = p_cName + 1; *p_cDigit >= '0' && *p_cDigit <= '9'; ++p_cDigit)
    {
      uiOffset = uiOffset * 10 + (uint64_t)(*p_cDigit - '0');
    }

    const char* p_cFullName = p_cName[0] == '/' ? gmBinaryReaderStringAt(symbolNames, uiOffset) : p_cName;

    if (!p_cFullName || !stringCompare(p_cFullName, p_cWanted))
    {
      continue;
    }

    size_t lLength = p_sections[ui].SizeOfRawData;

    if (p_sections[ui].Misc.VirtualSize && p_sections[ui].Misc.VirtualSize < lLength)
    {
      lLength = p_sections[ui].Misc.VirtualSize;
    }

    if ((uint64_t)p_sections[ui].PointerToRawData + lLength > lSize)
    {
      return (gmBinaryData){0};
    }

    return (gmBinaryData){p_view + p_sections[ui].PointerToRawData, lLength};
  }

  return (gmBinaryData){0};
}

/**
 * Collects the function symbols of the COFF symbol table, if the file has one.
 */
static void loadSymbols(ModuleInfo* p_module, const uint8_t* p_view, size_t lSize, const IMAGE_NT_HEADERS* p_nt)
{
  const uint64_t uiTableOffset = p_nt->FileHeader.PointerToSymbolTable;
  const uint64_t uiEntries     = p_nt->FileHeader.NumberOfSymbols;

  if (!uiTableOffset || uiTableOffset % 2 || !uiEntries || uiTableOffset + uiEntries * IMAGE_SIZEOF_SYMBOL > lSize)
  {
    return;
  }

  // Sized for the worst case
  p_module->p_symbols =
      gmVirtualAlloc(nullptr, uiEntries * sizeof(FunctionSymbol),
                     ALLOCATIONTYPE_MEM_RESERVE | ALLOCATIONTYPE_MEM_COMMIT, PROTECTMODE_PAGE_READWRITE);

  if (!p_module->p_symbols)
  {
    return;
  }

  p_module->p_symbolTable                = (const IMAGE_SYMBOL*)(p_view + uiTableOffset);
  const IMAGE_SECTION_HEADER* p_sections = IMAGE_FIRST_SECTION(p_nt);

  for (uint64_t ui = 0; ui < uiEntries; ui += 1ull + p_module->p_symbolTable[ui].NumberOfAuxSymbols)
  {
    const IMAGE_SYMBOL* p_symbol = &p_module->p_symbolTable[ui];

    if (ISFCN(p_symbol->Type) && p_symbol->SectionNumber >= 1 &&
        p_symbol->SectionNumber <= p_nt->FileHeader.NumberOfSections)
    {
      p_module->p_symbols[p_module->lSymbols++] =
          (FunctionSymbol){p_sections[p_symbol->SectionNumber - 1].VirtualAddress + p_symbol->Value, (uint32_t)ui};
    }
  }

  arraySort(p_module->p_symbols, p_module->lSymbols, sizeof(FunctionSymbol), compareRva);
}

/**
 * Reads the symbols and line table of the module file, if the file has them.
 */
static void loadModuleSymbols(ModuleInfo* p_module, const wchar_t* p_wcPath, const IMAGE_NT_HEADERS* p_loaded)
{
  p_module->file               = gmBinaryReaderMap(p_wcPath);
  const uint8_t* p_view        = p_module->file.p_data;
  const size_t lSize           = p_module->file.lSize;
  const IMAGE_NT_HEADERS* p_nt = lSize ? fileHeaders(p_view, lSize) : nullptr;

  if (!p_nt)
  {
    return;
  }

  p_module->uiImageBase = p_nt->OptionalHeader.ImageBase;

  // Catch cases where a loaded module is renamed and another dll is loaded at the same place.
  if (p_nt->FileHeader.TimeDateStamp != p_loaded->FileHeader.TimeDateStamp ||
      p_nt->OptionalHeader.SizeOfImage != p_loaded->OptionalHeader.SizeOfImage ||
      p_nt->OptionalHeader.CheckSum != p_loaded->OptionalHeader.CheckSum)
  {
    return;
  }

  const uint64_t uiStringsOffset =
      p_nt->FileHeader.PointerToSymbolTable + p_nt->FileHeader.NumberOfSymbols * (uint64_t)IMAGE_SIZEOF_SYMBOL;

  if (p_nt->FileHeader.PointerToSymbolTable && uiStringsOffset < lSize)
  {
    p_module->symbolNames = (gmBinaryData){p_view + uiStringsOffset, lSize - uiStringsOffset};
  }

  loadSymbols(p_module, p_view, lSize, p_nt);

  const gmBinaryData line   = fileSection(p_view, lSize, p_nt, p_module->symbolNames, FILESECTION_DEBUGLINES);
  const LineContext context = {
      .lineStrings = fileSection(p_view, lSize, p_nt, p_module->symbolNames, FILESECTION_DEBUGLINES_STRINGS),
      .strings     = fileSection(p_view, lSize, p_nt, p_module->symbolNames, FILESECTION_DEBUGSTRINGS),
      .uiImageBase = p_module->uiImageBase,
  };
  size_t lRows  = 0;
  size_t lFiles = 0;

  if (line.lSize)
  {
    parseLinePrograms(line, &context, nullptr, &lRows, nullptr, &lFiles);
  }

  char* p_cTables =
      lRows ? gmVirtualAlloc(nullptr, lFiles * sizeof(SourceFile) + lRows * sizeof(gmLineRow),
                             ALLOCATIONTYPE_MEM_RESERVE | ALLOCATIONTYPE_MEM_COMMIT, PROTECTMODE_PAGE_READWRITE)
            : nullptr;

  if (!p_cTables)
  {
    return;
  }

  p_module->p_files = (SourceFile*)p_cTables;
  p_module->p_rows  = (gmLineRow*)(p_cTables + lFiles * sizeof(SourceFile));
  parseLinePrograms(line, &context, p_module->p_rows, &p_module->lRows, p_module->p_files, &p_module->lFiles);
  arraySort(p_module->p_rows, p_module->lRows, sizeof(gmLineRow), compareLines);
}

/**
 * Returns the entry of the loaded module at p_cBase.
 * If the symbols for the module are not loaded, they are loaded now.
 */
static ModuleInfo* findModule(const char* p_cBase, const wchar_t* p_wcPath)
{
  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);

  for (size_t l = 0; l < g_lModules; ++l)
  {
    ModuleInfo* p_module = &g_arrModules[l];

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

  ModuleInfo* p_module  = &g_arrModules[g_lModules++];
  p_module->p_cBase     = p_cBase;
  p_module->uiTimeStamp = p_nt->FileHeader.TimeDateStamp;
  p_module->uiImageSize = p_nt->OptionalHeader.SizeOfImage;

  loadModuleSymbols(p_module, p_wcPath, p_nt);
  return p_module;
}

///////////////////////
/// LOOKUP

static void lookupLine(const ModuleInfo* p_module, uint32_t uiRva, gmSourceLocation* p_location)
{
  const size_t lRows = countUpTo(p_module->p_rows, p_module->lRows, sizeof(gmLineRow), uiRva);

  if (lRows && p_module->p_rows[lRows - 1].uiFile < p_module->lFiles)
  {
    const SourceFile* p_file = &p_module->p_files[p_module->p_rows[lRows - 1].uiFile];
    gmDebugInfoSetSource(p_location, p_file->p_cDirectory, p_file->p_cName ? p_file->p_cName : "?",
                         p_module->p_rows[lRows - 1].uiLine);
  }
}

/**
 * Finds the function that contains the code at uiRva in the symbol table.
 */
static void lookupFunction(const ModuleInfo* p_module, uint32_t uiRva, gmSourceLocation* p_location)
{
  const size_t lSymbols = countUpTo(p_module->p_symbols, p_module->lSymbols, sizeof(FunctionSymbol), uiRva);

  if (!lSymbols)
  {
    return;
  }

  const FunctionSymbol* p_function = &p_module->p_symbols[lSymbols - 1];
  const IMAGE_SYMBOL* p_symbol     = &p_module->p_symbolTable[p_function->uiIndex];
  char p_cShortName[9]             = {0};

  // Names up to 8 chars are stored in the symbol. They not zero terminated if they have exactly 8!
  const char* p_cName = p_symbol->N.Name.Short ? memcpy(p_cShortName, p_symbol->N.ShortName, 8)
                                               : gmBinaryReaderStringAt(p_module->symbolNames, p_symbol->N.Name.Long);

  if (p_cName)
  {
    gmDebugInfoSetFunction(p_location, p_cName,
                           p_location->uiVirtualAddress - (p_module->uiImageBase + p_function->uiRva));
  }
}

bool gmDwarfSupportLookup(const char* p_cBase, const wchar_t* p_wcPath, const void* p_address, bool bIsReturn,
                          gmSourceLocation* p_location)
{
  const ModuleInfo* p_module = findModule(p_cBase, p_wcPath);

  if (!p_module)
  {
    return false;
  }

  const uint64_t uiOffset      = (uint64_t)((const char*)p_address - p_cBase);
  const uint32_t uiRva         = (uint32_t)(uiOffset - (bIsReturn ? 1 : 0));
  p_location->uiVirtualAddress = p_module->uiImageBase + uiOffset;
  lookupLine(p_module, uiRva, p_location);
  lookupFunction(p_module, uiRva, p_location);
  return true;
}

void gmDwarfSupportRelease()
{
  for (size_t l = 0; l < g_lModules; ++l)
  {
    ModuleInfo* p_module = &g_arrModules[l];

    if (p_module->p_files)
    {
      gmVirtualFree(p_module->p_files, 0, FREETYPE_MEM_RELEASE); // p_rows is in the same block
    }

    if (p_module->p_symbols)
    {
      gmVirtualFree(p_module->p_symbols, 0, FREETYPE_MEM_RELEASE);
    }

    if (p_module->file.p_data)
    {
      gmBinaryReaderUnmap(p_module->file);
    }

    *p_module = (ModuleInfo){0};
  }

  g_lModules = 0;
}

void gmDwarfSupportForget()
{
  memset(g_arrModules, 0, sizeof(g_arrModules));
  g_lModules = 0;
}
