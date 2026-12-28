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
 * gmPdbSupport.c - Function names and source lines from the PDB files of Visual Studio and clang-cl builds
 *
 * https://llvm.org/docs/PDB/index.html
 * https://github.com/microsoft/microsoft-pdb
 */

#include "gmPdbSupport.h"

#include "gmBinaryReader.h"
#include "gmCompilerSupport.h"
#include "gmDebugSupportCommon.h"
#include "gmOSInterface.h"

// OS (headers only, nothing is linked)
#include <windows.h>

// STD
#include <stddef.h>
#include <stdint.h>

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// DEFINITIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

/**
 * Start of every MSF 7 file
 */
static const uint8_t MSF_MAGIC[32] = "Microsoft C/C++ MSF 7.00\r\n\x1a"
                                     "DS\0\0";

constexpr uint32_t STREAM_PDB_INFO = 1;
constexpr uint32_t STREAM_DBI      = 3;

/**
 * Size of a stream that does not exist in the stream directory
 */
constexpr uint32_t NIL_STREAM_SIZE = 0xFFFFFFFF;

/**
 * Stream number of a compiland without symbols
 */
constexpr uint16_t NO_STREAM = 0xFFFF;

/**
 * Line numbers the compiler gives code that has no source line
 */
constexpr uint32_t LINE_HIDDEN     = 0xFEEFEE;
constexpr uint32_t LINE_HIDDEN_OLD = 0xF00F00;

// CodeView constants from cvinfo.h of microsoft-pdb

constexpr uint64_t RSDS_SIGNATURE            = 0x53445352;
constexpr uint64_t CV_SIGNATURE_C13          = 4;
constexpr uint64_t NAMES_SIGNATURE           = 0xEFFEEFFE;
constexpr uint64_t SECTION_CONTRIBUTIONS_V60 = 0xF12EBA2D;
constexpr uint64_t SECTION_CONTRIBUTIONS_V2  = 0xF13151E4;

constexpr uint64_t DEBUG_S_LINES      = 0xF2;
constexpr uint64_t DEBUG_S_FILECHKSMS = 0xF4;

constexpr uint64_t S_LPROC32        = 0x110F;
constexpr uint64_t S_GPROC32        = 0x1110;
constexpr uint64_t S_LPROC32_ID     = 0x1146;
constexpr uint64_t S_GPROC32_ID     = 0x1147;
constexpr uint64_t S_LPROC32_DPC    = 0x1155;
constexpr uint64_t S_LPROC32_DPC_ID = 0x1156;

/**
 * A range of code of one compiland.
 */
typedef struct
{
  uint32_t uiRva;
  uint32_t uiSize;
  uint32_t uiCompiland;
} Contribution;

typedef struct
{
  uint32_t uiRva;
  uint32_t uiSize;

  const char* p_cName;
} PdbFunction;

typedef struct
{
  uint16_t iStream;
  uint32_t uiSymbolBytes;
  uint32_t uiC11Bytes;
  uint32_t uiC13Bytes;

  /**
   * True if the tables are read
   */
  bool bLoaded;

  /**
   * Copy of the stream
   */
  const uint8_t* p_stream;

  /**
   * Sorted by RVA
   */
  PdbFunction* p_functions;
  size_t lFunctions;

  /**
   * Sorted by RVA, in the same pages as p_functions. uiFile is an offset in the /names strings.
   */
  gmLineRow* p_lines;
  size_t lLines;
} Compiland;

struct gmPdb
{
  /**
   * The mapped PDB file
   */
  gmBinaryData file;
  uint32_t uiBlockSize;

  /**
   * Copy of the stream directory
   */
  const uint32_t* p_uiDirectory;
  size_t lDirectoryWords;

  /**
   * Copy of the /names stream, and the strings in it
   */
  const uint8_t* p_namesStream;
  gmBinaryData names;

  Compiland* p_compilands;
  size_t lCompilands;

  /**
   * Code only, sorted by RVA
   */
  Contribution* p_contributions;
  size_t lContributions;

  /**
   * RVA of each section of the module, the PDB addresses code as section and offset
   */
  uint32_t uiSections;
  uint32_t p_arrSectionRva[];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// IMPLEMENTATION
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////
/// HELPERS

static void* allocatePages(uint64_t uiSize)
{
  return gmVirtualAlloc(nullptr, uiSize, ALLOCATIONTYPE_MEM_RESERVE | ALLOCATIONTYPE_MEM_COMMIT,
                        PROTECTMODE_PAGE_READWRITE);
}

static void freePages(const void* p_memory)
{
  if (p_memory)
  {
    gmVirtualFree((void*)p_memory, 0, FREETYPE_MEM_RELEASE);
  }
}

/**
 * Returns the bytes from uiStart to uiEnd of data.
 */
static gmBinaryData subrange(gmBinaryData data, uint64_t uiStart, uint64_t uiEnd)
{
  uiEnd   = uiEnd < data.lSize ? uiEnd : data.lSize;
  uiStart = uiStart < uiEnd ? uiStart : uiEnd;
  return (gmBinaryData){data.p_data + uiStart, (size_t)(uiEnd - uiStart)};
}

static bool toRva(const gmPdb* p_pdb, uint64_t uiSection, uint64_t uiOffset, uint32_t* p_uiRva)
{
  if (uiSection < 1 || uiSection > p_pdb->uiSections)
  {
    return false;
  }

  *p_uiRva = p_pdb->p_arrSectionRva[uiSection - 1] + (uint32_t)uiOffset;
  return true;
}

///////////////////////
/// MSF STREAMS

static uint32_t streamSize(const gmPdb* p_pdb, uint32_t uiStream)
{
  if (uiStream >= p_pdb->p_uiDirectory[0])
  {
    return 0;
  }

  const uint32_t uiSize = p_pdb->p_uiDirectory[1 + uiStream];
  return uiSize == NIL_STREAM_SIZE ? 0 : uiSize;
}

/**
 * Copies the first uiMaxBytes of a stream into new pages. The caller must free them.
 *
 * @return The binary data, or empty data if the stream is empty or a block of it is outside the file.
 */
static gmBinaryData readStream(const gmPdb* p_pdb, uint32_t uiStream, uint64_t uiMaxBytes)
{
  const uint64_t uiBlockSize = p_pdb->uiBlockSize;
  const uint64_t uiSize      = streamSize(p_pdb, uiStream) < uiMaxBytes ? streamSize(p_pdb, uiStream) : uiMaxBytes;

  if (!uiSize)
  {
    return (gmBinaryData){0};
  }

  uint64_t uiList = 1 + (uint64_t)p_pdb->p_uiDirectory[0];

  for (uint32_t ui = 0; ui < uiStream; ++ui)
  {
    uiList += (streamSize(p_pdb, ui) + uiBlockSize - 1) / uiBlockSize;
  }

  const uint64_t uiBlocks = (uiSize + uiBlockSize - 1) / uiBlockSize;
  uint8_t* p_data         = uiList + uiBlocks <= p_pdb->lDirectoryWords ? allocatePages(uiSize) : nullptr;

  if (!p_data)
  {
    return (gmBinaryData){0};
  }

  for (uint64_t ui = 0; ui < uiBlocks; ++ui)
  {
    const uint64_t uiOffset = p_pdb->p_uiDirectory[uiList + ui] * uiBlockSize;
    const uint64_t uiChunk  = uiSize - ui * uiBlockSize < uiBlockSize ? uiSize - ui * uiBlockSize : uiBlockSize;

    if (uiOffset + uiChunk > p_pdb->file.lSize)
    {
      freePages(p_data);
      return (gmBinaryData){0};
    }

    memcpy(p_data + ui * uiBlockSize, p_pdb->file.p_data + uiOffset, uiChunk);
  }

  return (gmBinaryData){p_data, (size_t)uiSize};
}

/**
 * Checks the MSF header and copies the stream directory.
 */
static bool readDirectory(gmPdb* p_pdb)
{
  gmBinaryCursor cursor = gmBinaryReaderStart(p_pdb->file);

  if (!gmBinaryReaderHas(&cursor, sizeof(MSF_MAGIC)))
  {
    return false;
  }

  for (size_t l = 0; l < sizeof(MSF_MAGIC); ++l)
  {
    if (cursor.p_position[l] != MSF_MAGIC[l])
    {
      return false;
    }
  }

  gmBinaryReaderAdvance(&cursor, sizeof(MSF_MAGIC));
  const uint64_t uiBlockSize = gmBinaryReaderFixed(&cursor, 4);
  gmBinaryReaderAdvance(&cursor, 8); // free block map, number of blocks
  const uint64_t uiDirectoryBytes = gmBinaryReaderFixed(&cursor, 4);
  gmBinaryReaderAdvance(&cursor, 4); // unknown
  const uint64_t uiBlockMap = gmBinaryReaderFixed(&cursor, 4);

  if (cursor.bBad || uiBlockSize < 512 || uiBlockSize > 65536 || (uiBlockSize & (uiBlockSize - 1)) ||
      uiDirectoryBytes < 4 || uiDirectoryBytes % 4)
  {
    return false;
  }

  uint32_t* p_uiDirectory = allocatePages(uiDirectoryBytes);

  if (!p_uiDirectory)
  {
    return false;
  }

  p_pdb->uiBlockSize     = (uint32_t)uiBlockSize;
  p_pdb->p_uiDirectory   = p_uiDirectory;
  p_pdb->lDirectoryWords = uiDirectoryBytes / 4;

  // The block map lists the blocks of the stream directory
  gmBinaryCursor blockMap = gmBinaryReaderStart(p_pdb->file);
  gmBinaryReaderAdvance(&blockMap, uiBlockMap * uiBlockSize);

  for (uint64_t uiCopied = 0; uiCopied < uiDirectoryBytes; uiCopied += uiBlockSize)
  {
    const uint64_t uiOffset = gmBinaryReaderFixed(&blockMap, 4) * uiBlockSize;
    const uint64_t uiChunk  = uiDirectoryBytes - uiCopied < uiBlockSize ? uiDirectoryBytes - uiCopied : uiBlockSize;

    if (blockMap.bBad || uiOffset + uiChunk > p_pdb->file.lSize)
    {
      return false;
    }

    memcpy((uint8_t*)p_uiDirectory + uiCopied, p_pdb->file.p_data + uiOffset, uiChunk);
  }

  return 1 + (uint64_t)p_uiDirectory[0] <= p_pdb->lDirectoryWords;
}

///////////////////////
/// PDB INFO AND DBI STREAMS

/**
 * Checks the GUID in the PDB info stream and reads the /names stream it refers to.
 */
static bool readInfo(gmPdb* p_pdb, const uint8_t* p_guid)
{
  const gmBinaryData info = readStream(p_pdb, STREAM_PDB_INFO, SIZE_MAX);
  gmBinaryCursor cursor   = gmBinaryReaderStart(info);
  gmBinaryReaderAdvance(&cursor, 12); // version, time stamp, age
  bool bMatch = gmBinaryReaderHas(&cursor, 16);

  for (size_t l = 0; bMatch && l < 16; ++l)
  {
    bMatch = cursor.p_position[l] == p_guid[l];
  }

  gmBinaryReaderAdvance(&cursor, 16);

  // Named stream map
  const uint64_t uiStringsSize = gmBinaryReaderFixed(&cursor, 4);
  const gmBinaryData strings   = gmBinaryReaderHas(&cursor, uiStringsSize)
                                     ? (gmBinaryData){cursor.p_position, (size_t)uiStringsSize}
                                     : (gmBinaryData){0};
  gmBinaryReaderAdvance(&cursor, uiStringsSize);
  gmBinaryReaderAdvance(&cursor, 4); // number of entries
  const uint64_t uiCapacity     = gmBinaryReaderFixed(&cursor, 4);
  const uint64_t uiPresentWords = gmBinaryReaderFixed(&cursor, 4);
  gmBinaryCursor present = gmBinaryReaderHas(&cursor, uiPresentWords * 4)
                               ? (gmBinaryCursor){cursor.p_position, cursor.p_position + uiPresentWords * 4, false}
                               : (gmBinaryCursor){0};
  gmBinaryReaderAdvance(&cursor, uiPresentWords * 4);
  gmBinaryReaderAdvance(&cursor, gmBinaryReaderFixed(&cursor, 4) * 4); // bit vector of the deleted buckets
  uint64_t uiNamesStream = NO_STREAM;
  uint64_t uiPresent     = 0;

  for (uint64_t uiBucket = 0; bMatch && uiBucket < uiCapacity && !cursor.bBad && !present.bBad; ++uiBucket)
  {
    if (uiBucket % 32 == 0)
    {
      uiPresent = gmBinaryReaderFixed(&present, 4);
    }

    if (!((uiPresent >> (uiBucket % 32)) & 1))
    {
      continue;
    }

    const char* p_cName    = gmBinaryReaderStringAt(strings, gmBinaryReaderFixed(&cursor, 4));
    const uint64_t uiValue = gmBinaryReaderFixed(&cursor, 4);

    if (p_cName && stringCompare(p_cName, "/names"))
    {
      uiNamesStream = uiValue;
    }
  }

  freePages(info.p_data);

  // String table
  const gmBinaryData names =
      uiNamesStream <= UINT32_MAX && bMatch ? readStream(p_pdb, (uint32_t)uiNamesStream, SIZE_MAX) : (gmBinaryData){0};
  gmBinaryCursor table = gmBinaryReaderStart(names);
  p_pdb->p_namesStream = names.p_data;

  if (gmBinaryReaderFixed(&table, 4) == NAMES_SIGNATURE && gmBinaryReaderAdvance(&table, 4))
  {
    const uint64_t uiSize = gmBinaryReaderFixed(&table, 4);
    p_pdb->names =
        gmBinaryReaderHas(&table, uiSize) ? (gmBinaryData){table.p_position, (size_t)uiSize} : (gmBinaryData){0};
  }

  return bMatch;
}

/**
 * Reads the module info substream of the DBI stream. When p_compilands is nullptr the entries are only counted.
 */
static size_t readModuleInfo(gmBinaryData modules, Compiland* p_compilands)
{
  gmBinaryCursor cursor = gmBinaryReaderStart(modules);
  size_t lCount         = 0;

  while (cursor.p_position < cursor.p_end && !cursor.bBad)
  {
    gmBinaryReaderAdvance(&cursor, 34); // unused, first section contribution, flags
    const uint64_t uiStream      = gmBinaryReaderFixed(&cursor, 2);
    const uint64_t uiSymbolBytes = gmBinaryReaderFixed(&cursor, 4);
    const uint64_t uiC11Bytes    = gmBinaryReaderFixed(&cursor, 4);
    const uint64_t uiC13Bytes    = gmBinaryReaderFixed(&cursor, 4);
    gmBinaryReaderAdvance(&cursor, 16); // number of source files, padding, unused, source and PDB file name indices
    gmBinaryReaderString(&cursor);      // module name
    gmBinaryReaderString(&cursor);      // object file name

    if (cursor.bBad)
    {
      break;
    }

    if (p_compilands)
    {
      p_compilands[lCount] = (Compiland){.iStream       = (uint16_t)uiStream,
                                         .uiSymbolBytes = (uint32_t)uiSymbolBytes,
                                         .uiC11Bytes    = (uint32_t)uiC11Bytes,
                                         .uiC13Bytes    = (uint32_t)uiC13Bytes};
    }

    ++lCount;

    // Entries are aligned to 4 bytes
    gmBinaryReaderAdvance(&cursor, (4 - (size_t)(cursor.p_position - modules.p_data) % 4) % 4);
  }

  return lCount;
}

/**
 * Collects the code contributions of the section contribution substream of the DBI stream.
 */
static bool readContributions(gmPdb* p_pdb, gmBinaryData contributions)
{
  gmBinaryCursor cursor    = gmBinaryReaderStart(contributions);
  const uint64_t uiVersion = gmBinaryReaderFixed(&cursor, 4);
  const size_t lEntrySize  = uiVersion == SECTION_CONTRIBUTIONS_V60  ? 28
                             : uiVersion == SECTION_CONTRIBUTIONS_V2 ? 32
                                                                     : 0;
  const size_t lEntries    = lEntrySize ? (size_t)(cursor.p_end - cursor.p_position) / lEntrySize : 0;

  p_pdb->p_contributions = lEntries ? allocatePages(lEntries * sizeof(Contribution)) : nullptr;

  if (!p_pdb->p_contributions)
  {
    return false;
  }

  for (size_t l = 0; l < lEntries; ++l)
  {
    gmBinaryCursor entry     = {cursor.p_position + l * lEntrySize, cursor.p_position + (l + 1) * lEntrySize, false};
    const uint64_t uiSection = gmBinaryReaderFixed(&entry, 2);
    gmBinaryReaderAdvance(&entry, 2); // padding
    const uint64_t uiOffset          = gmBinaryReaderFixed(&entry, 4);
    const uint64_t uiSize            = gmBinaryReaderFixed(&entry, 4);
    const uint64_t uiCharacteristics = gmBinaryReaderFixed(&entry, 4);
    const uint64_t uiCompiland       = gmBinaryReaderFixed(&entry, 2);
    uint32_t uiRva;

    if ((uiCharacteristics & IMAGE_SCN_CNT_CODE) && uiSize && uiCompiland < p_pdb->lCompilands &&
        toRva(p_pdb, uiSection, uiOffset, &uiRva))
    {
      p_pdb->p_contributions[p_pdb->lContributions++] = (Contribution){uiRva, (uint32_t)uiSize, (uint32_t)uiCompiland};
    }
  }

  arraySort(p_pdb->p_contributions, p_pdb->lContributions, sizeof(Contribution), compareRva);
  return true;
}

/**
 * Checks the age in the DBI stream and reads its compilands and code contributions.
 */
static bool readDbi(gmPdb* p_pdb, uint32_t uiAge)
{
  const gmBinaryData dbi = readStream(p_pdb, STREAM_DBI, SIZE_MAX);
  gmBinaryCursor cursor  = gmBinaryReaderStart(dbi);

  const uint64_t uiSignature = gmBinaryReaderFixed(&cursor, 4);
  gmBinaryReaderAdvance(&cursor, 4); // version
  const uint64_t uiDbiAge = gmBinaryReaderFixed(&cursor, 4);
  gmBinaryReaderAdvance(&cursor, 12); // stream numbers, build and DLL versions
  const uint64_t uiModulesSize       = gmBinaryReaderFixed(&cursor, 4);
  const uint64_t uiContributionsSize = gmBinaryReaderFixed(&cursor, 4);
  gmBinaryReaderAdvance(&cursor, 32); // the sizes of the other substreams, flags and machine

  // The substreams
  const gmBinaryData modules = gmBinaryReaderHas(&cursor, uiModulesSize)
                                   ? (gmBinaryData){cursor.p_position, (size_t)uiModulesSize}
                                   : (gmBinaryData){0};
  gmBinaryReaderAdvance(&cursor, uiModulesSize);
  const gmBinaryData contributions = gmBinaryReaderHas(&cursor, uiContributionsSize)
                                         ? (gmBinaryData){cursor.p_position, (size_t)uiContributionsSize}
                                         : (gmBinaryData){0};

  const size_t lCompilands = readModuleInfo(modules, nullptr);
  bool bOk                 = !cursor.bBad && uiSignature == 0xFFFFFFFF && uiDbiAge == uiAge && lCompilands;

  if (bOk)
  {
    p_pdb->p_compilands = allocatePages(lCompilands * sizeof(Compiland));
    bOk                 = p_pdb->p_compilands != nullptr;
  }

  if (bOk)
  {
    p_pdb->lCompilands = readModuleInfo(modules, p_pdb->p_compilands);
    bOk                = readContributions(p_pdb, contributions);
  }

  freePages(dbi.p_data);
  return bOk;
}

///////////////////////
/// COMPILANDS

static bool isProcedure(uint64_t uiKind)
{
  return uiKind == S_LPROC32 || uiKind == S_GPROC32 || uiKind == S_LPROC32_ID || uiKind == S_GPROC32_ID ||
         uiKind == S_LPROC32_DPC || uiKind == S_LPROC32_DPC_ID;
}

/**
 * Collects the procedure symbols of a compiland. When p_functions is nullptr the entries are only counted.
 */
static void readProcedures(const gmPdb* p_pdb, gmBinaryData symbols, PdbFunction* p_functions, size_t* p_lFunctions)
{
  gmBinaryCursor cursor = gmBinaryReaderStart(symbols);

  while (cursor.p_position < cursor.p_end && !cursor.bBad)
  {
    const uint64_t uiLength = gmBinaryReaderFixed(&cursor, 2);

    if (!gmBinaryReaderHas(&cursor, uiLength))
    {
      break;
    }

    gmBinaryCursor record  = {cursor.p_position, cursor.p_position + uiLength, false};
    cursor.p_position     += uiLength;

    if (!isProcedure(gmBinaryReaderFixed(&record, 2)))
    {
      continue;
    }

    gmBinaryReaderAdvance(&record, 12); // parent, end and next symbol
    const uint64_t uiSize = gmBinaryReaderFixed(&record, 4);
    gmBinaryReaderAdvance(&record, 12); // debug start, debug end, type
    const uint64_t uiOffset  = gmBinaryReaderFixed(&record, 4);
    const uint64_t uiSection = gmBinaryReaderFixed(&record, 2);
    gmBinaryReaderAdvance(&record, 1); // flags
    const char* p_cName = gmBinaryReaderString(&record);
    uint32_t uiRva;

    if (!p_cName || !toRva(p_pdb, uiSection, uiOffset, &uiRva))
    {
      continue;
    }

    if (p_functions)
    {
      p_functions[*p_lFunctions] = (PdbFunction){uiRva, (uint32_t)uiSize, p_cName};
    }

    ++*p_lFunctions;
  }
}

/**
 * Adds a row to the lines of a subsection, which start at index lFirst.
 */
static void addLine(gmLineRow* p_lines, size_t* p_lLines, size_t lFirst, uint32_t* p_uiLastRva, gmLineRow line)
{
  if (*p_lLines == lFirst || *p_uiLastRva != line.uiRva)
  {
    ++*p_lLines;
  }

  if (p_lines)
  {
    p_lines[*p_lLines - 1] = line;
  }

  *p_uiLastRva = line.uiRva;
}

/**
 * Reads the next C13 debug subsection.
 */
static bool nextSubsection(gmBinaryCursor* p_cursor, uint64_t* p_uiKind, gmBinaryData* p_data)
{
  *p_uiKind               = gmBinaryReaderFixed(p_cursor, 4);
  const uint64_t uiLength = gmBinaryReaderFixed(p_cursor, 4);

  if (!gmBinaryReaderHas(p_cursor, uiLength))
  {
    return false;
  }

  *p_data                  = (gmBinaryData){p_cursor->p_position, (size_t)uiLength};
  const uint64_t uiPadded  = (uiLength + 3) & ~3ull;
  const uint64_t uiLeft    = (uint64_t)(p_cursor->p_end - p_cursor->p_position);
  p_cursor->p_position    += uiPadded < uiLeft ? uiPadded : uiLeft;
  return true;
}

/**
 * Reads a DEBUG_S_LINES subsection. When p_lines is nullptr the entries are only counted.
 */
static void readLineSubsection(const gmPdb* p_pdb, gmBinaryData data, gmBinaryData checksums, gmLineRow* p_lines,
                               size_t* p_lLines)
{
  gmBinaryCursor cursor    = gmBinaryReaderStart(data);
  const uint64_t uiOffset  = gmBinaryReaderFixed(&cursor, 4);
  const uint64_t uiSection = gmBinaryReaderFixed(&cursor, 2);
  gmBinaryReaderAdvance(&cursor, 2); // Flags
  const uint64_t uiCodeSize = gmBinaryReaderFixed(&cursor, 4);
  uint32_t uiStart;

  if (cursor.bBad || !toRva(p_pdb, uiSection, uiOffset, &uiStart))
  {
    return;
  }

  const size_t lFirst = *p_lLines;
  uint32_t uiLastRva  = 0;

  while (cursor.p_position < cursor.p_end)
  {
    const uint8_t* p_block     = cursor.p_position;
    const uint64_t uiFile      = gmBinaryReaderFixed(&cursor, 4); // offset of the file entry in the checksums
    const uint64_t uiCount     = gmBinaryReaderFixed(&cursor, 4);
    const uint64_t uiBlockSize = gmBinaryReaderFixed(&cursor, 4);

    if (cursor.bBad || uiBlockSize < 12 + uiCount * 8 || uiBlockSize > (uint64_t)(cursor.p_end - p_block))
    {
      break;
    }

    gmBinaryCursor lines = {cursor.p_position, p_block + uiBlockSize, false};
    cursor.p_position    = p_block + uiBlockSize;

    // A file entry starts with the offset of the file name in the /names strings
    gmBinaryCursor checksum = gmBinaryReaderStart(checksums);
    gmBinaryReaderAdvance(&checksum, uiFile);
    const uint64_t uiName = gmBinaryReaderFixed(&checksum, 4);

    for (uint64_t ui = 0; ui < uiCount; ++ui)
    {
      const uint64_t uiLineOffset = gmBinaryReaderFixed(&lines, 4);
      const uint32_t uiLine       = (uint32_t)gmBinaryReaderFixed(&lines, 4) & 0xFFFFFF;
      const bool bHidden          = checksum.bBad || uiLine == LINE_HIDDEN || uiLine == LINE_HIDDEN_OLD;

      addLine(p_lines, p_lLines, lFirst, &uiLastRva,
              (gmLineRow){uiStart + (uint32_t)uiLineOffset, uiLine, bHidden ? NO_FILE : (uint32_t)uiName});
    }
  }

  addLine(p_lines, p_lLines, lFirst, &uiLastRva, (gmLineRow){uiStart + (uint32_t)uiCodeSize, 0, NO_FILE});
}

/**
 * Reads the line tables of a compiland. When p_lines is nullptr the entries are only counted.
 */
static void readLines(const gmPdb* p_pdb, gmBinaryData subsections, gmLineRow* p_lines, size_t* p_lLines)
{
  gmBinaryData checksums = {0};
  gmBinaryData data;
  uint64_t uiKind;

  for (gmBinaryCursor cursor = gmBinaryReaderStart(subsections); nextSubsection(&cursor, &uiKind, &data);)
  {
    if (uiKind == DEBUG_S_FILECHKSMS)
    {
      checksums = data;
    }
  }

  for (gmBinaryCursor cursor = gmBinaryReaderStart(subsections); nextSubsection(&cursor, &uiKind, &data);)
  {
    if (uiKind == DEBUG_S_LINES)
    {
      readLineSubsection(p_pdb, data, checksums, p_lines, p_lLines);
    }
  }
}

/**
 * Reads the functions and line tables of a compiland from the stream.
 */
static void loadCompiland(const gmPdb* p_pdb, Compiland* p_compiland)
{
  p_compiland->bLoaded = true;

  if (p_compiland->iStream == NO_STREAM)
  {
    return;
  }

  const uint64_t uiLinesStart    = (uint64_t)p_compiland->uiSymbolBytes + p_compiland->uiC11Bytes;
  const gmBinaryData stream      = readStream(p_pdb, p_compiland->iStream, uiLinesStart + p_compiland->uiC13Bytes);
  gmBinaryCursor cursor          = gmBinaryReaderStart(stream);
  const gmBinaryData symbols     = subrange(stream, 4, p_compiland->uiSymbolBytes);
  const gmBinaryData subsections = subrange(stream, uiLinesStart, uiLinesStart + p_compiland->uiC13Bytes);
  size_t lFunctions              = 0;
  size_t lLines                  = 0;
  p_compiland->p_stream          = stream.p_data;

  if (gmBinaryReaderFixed(&cursor, 4) == CV_SIGNATURE_C13)
  {
    readProcedures(p_pdb, symbols, nullptr, &lFunctions);
    readLines(p_pdb, subsections, nullptr, &lLines);
  }

  uint8_t* p_tables =
      lFunctions + lLines ? allocatePages(lFunctions * sizeof(PdbFunction) + lLines * sizeof(gmLineRow)) : nullptr;

  if (!p_tables)
  {
    return;
  }

  p_compiland->p_functions = (PdbFunction*)p_tables;
  p_compiland->p_lines     = (gmLineRow*)(p_tables + lFunctions * sizeof(PdbFunction));
  readProcedures(p_pdb, symbols, p_compiland->p_functions, &p_compiland->lFunctions);
  readLines(p_pdb, subsections, p_compiland->p_lines, &p_compiland->lLines);
  arraySort(p_compiland->p_functions, p_compiland->lFunctions, sizeof(PdbFunction), compareRva);
  arraySort(p_compiland->p_lines, p_compiland->lLines, sizeof(gmLineRow), compareLines);
}

/**
 * Returns the compiland that contains the code at uiRva, and reads its tables on the first lookup in it.
 */
static const Compiland* findCompiland(gmPdb* p_pdb, uint32_t uiRva)
{
  const size_t lCount = countUpTo(p_pdb->p_contributions, p_pdb->lContributions, sizeof(Contribution), uiRva);

  if (!lCount || uiRva - p_pdb->p_contributions[lCount - 1].uiRva >= p_pdb->p_contributions[lCount - 1].uiSize)
  {
    return nullptr;
  }

  Compiland* p_compiland = &p_pdb->p_compilands[p_pdb->p_contributions[lCount - 1].uiCompiland];

  if (!p_compiland->bLoaded)
  {
    loadCompiland(p_pdb, p_compiland);
  }

  return p_compiland;
}

///////////////////////
/// OPEN AND LOOKUP

void gmPdbSupportClose(gmPdb* p_pdb)
{
  for (size_t l = 0; l < p_pdb->lCompilands; ++l)
  {
    freePages(p_pdb->p_compilands[l].p_stream);
    freePages(p_pdb->p_compilands[l].p_functions); // p_lines is in the same pages
  }

  freePages(p_pdb->p_uiDirectory);
  freePages(p_pdb->p_namesStream);
  freePages(p_pdb->p_compilands);
  freePages(p_pdb->p_contributions);
  gmBinaryReaderUnmap(p_pdb->file);
  freePages(p_pdb);
}

static gmPdb* openPdb(const wchar_t* p_wcPath, const uint8_t* p_guid, uint32_t uiAge, const IMAGE_NT_HEADERS* p_nt)
{
  const gmBinaryData file = gmBinaryReaderMap(p_wcPath);

  if (!file.lSize)
  {
    return nullptr;
  }

  const uint32_t uiSections = p_nt->FileHeader.NumberOfSections;
  gmPdb* p_pdb              = allocatePages(sizeof(gmPdb) + uiSections * sizeof(uint32_t));

  if (!p_pdb)
  {
    gmBinaryReaderUnmap(file);
    return nullptr;
  }

  p_pdb->file       = file;
  p_pdb->uiSections = uiSections;

  for (uint32_t ui = 0; ui < uiSections; ++ui)
  {
    p_pdb->p_arrSectionRva[ui] = IMAGE_FIRST_SECTION(p_nt)[ui].VirtualAddress;
  }

  if (!readDirectory(p_pdb) || !readInfo(p_pdb, p_guid) || !readDbi(p_pdb, uiAge))
  {
    gmPdbSupportClose(p_pdb);
    return nullptr;
  }

  return p_pdb;
}

gmPdb* gmPdbSupportOpen(const char* p_cBase, const wchar_t* p_wcModulePath)
{
  const IMAGE_NT_HEADERS* p_nt = (const IMAGE_NT_HEADERS*)(p_cBase + ((const IMAGE_DOS_HEADER*)p_cBase)->e_lfanew);
  const IMAGE_DATA_DIRECTORY* p_directory = &p_nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
  gmBinaryCursor record                   = {0};

  for (uint32_t ui  = 0; p_nt->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_DEBUG &&
                         ui + sizeof(IMAGE_DEBUG_DIRECTORY) <= p_directory->Size;
       ui          += sizeof(IMAGE_DEBUG_DIRECTORY))
  {
    IMAGE_DEBUG_DIRECTORY entry;
    memcpy(&entry, p_cBase + p_directory->VirtualAddress + ui, sizeof(entry));

    if (entry.Type == IMAGE_DEBUG_TYPE_CODEVIEW && entry.AddressOfRawData)
    {
      record = gmBinaryReaderStart((gmBinaryData){(const uint8_t*)p_cBase + entry.AddressOfRawData, entry.SizeOfData});
    }
  }

  if (gmBinaryReaderFixed(&record, 4) != RSDS_SIGNATURE)
  {
    return nullptr;
  }

  const uint8_t* p_guid = record.p_position;
  gmBinaryReaderAdvance(&record, 16);
  const uint32_t uiAge   = (uint32_t)gmBinaryReaderFixed(&record, 4);
  const char* p_cPdbPath = gmBinaryReaderString(&record);

  if (!p_cPdbPath)
  {
    return nullptr;
  }

  // The path the linker wrote, usually in the build directory
  wchar_t p_wcPath[MAX_PATH];
  gmPdb* p_pdb = gmMultiByteToWideChar(CP_UTF8, p_cPdbPath, -1, p_wcPath, MAX_PATH) > 0
                     ? openPdb(p_wcPath, p_guid, uiAge, p_nt)
                     : nullptr;

  if (p_pdb)
  {
    return p_pdb;
  }

  // The same file name next to the module
  size_t lDirectory       = 0;
  const char* p_cFileName = p_cPdbPath;

  for (size_t l = 0; p_wcModulePath[l]; ++l)
  {
    lDirectory = p_wcModulePath[l] == L'\\' || p_wcModulePath[l] == L'/' ? l + 1 : lDirectory;
  }

  for (const char* p_c = p_cPdbPath; *p_c; ++p_c)
  {
    p_cFileName = *p_c == '\\' || *p_c == '/' ? p_c + 1 : p_cFileName;
  }

  if (lDirectory >= MAX_PATH)
  {
    return nullptr;
  }

  for (size_t l = 0; l < lDirectory; ++l)
  {
    p_wcPath[l] = p_wcModulePath[l];
  }

  return gmMultiByteToWideChar(CP_UTF8, p_cFileName, -1, p_wcPath + lDirectory, (int)(MAX_PATH - lDirectory)) > 0
             ? openPdb(p_wcPath, p_guid, uiAge, p_nt)
             : nullptr;
}

const char* gmPdbSupportFindFunction(gmPdb* p_pdb, uint32_t uiRva, uint32_t* p_uiStartRva)
{
  const Compiland* p_compiland = findCompiland(p_pdb, uiRva);
  const size_t lCount =
      p_compiland ? countUpTo(p_compiland->p_functions, p_compiland->lFunctions, sizeof(PdbFunction), uiRva) : 0;

  if (!lCount)
  {
    return nullptr;
  }

  const PdbFunction* p_function = &p_compiland->p_functions[lCount - 1];

  if (uiRva - p_function->uiRva >= p_function->uiSize)
  {
    return nullptr;
  }

  *p_uiStartRva = p_function->uiRva;
  return p_function->p_cName;
}

const char* gmPdbSupportFindLine(gmPdb* p_pdb, uint32_t uiRva, uint32_t* p_uiLine)
{
  const Compiland* p_compiland = findCompiland(p_pdb, uiRva);
  const size_t lCount =
      p_compiland ? countUpTo(p_compiland->p_lines, p_compiland->lLines, sizeof(gmLineRow), uiRva) : 0;

  if (!lCount || p_compiland->p_lines[lCount - 1].uiFile == NO_FILE)
  {
    return nullptr;
  }

  const char* p_cFile = gmBinaryReaderStringAt(p_pdb->names, p_compiland->p_lines[lCount - 1].uiFile);

  if (p_cFile)
  {
    *p_uiLine = p_compiland->p_lines[lCount - 1].uiLine;
  }

  return p_cFile;
}
