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
 * gmBinaryReader.c - Safe reading of untrusted binary files
 */

#include "gmBinaryReader.h"

#include "gmOSInterface.h"

static const uint8_t* findTerminator(const uint8_t* p_data, size_t lSize)
{
  for (size_t l = 0; l < lSize; ++l)
  {
    if (!p_data[l])
    {
      return p_data + l;
    }
  }

  return nullptr;
}

gmBinaryData gmBinaryReaderMap(const wchar_t* p_wcPath)
{
  void* p_file =
      gmCreateFileW(p_wcPath, DESIREDACCESS_GENERIC_READ, SHAREMODE_FILE_SHARE_READ | SHAREMODE_FILE_SHARE_DELETE,
                    CREATIONDISPOSITION_OPEN_EXISTING, 0);

  if (!p_file)
  {
    return (gmBinaryData){0};
  }

  uint64_t uiFileSize = 0;
  void* p_mapping     = gmGetFileSizeEx(p_file, &uiFileSize) && uiFileSize
                            ? gmCreateFileMappingW(p_file, PROTECTMODE_PAGE_READONLY)
                            : nullptr;
  gmCloseHandle(p_file);

  if (!p_mapping)
  {
    return (gmBinaryData){0};
  }

  const uint8_t* p_view = gmMapViewOfFile(p_mapping, DESIREDACCESS_FILE_MAP_READ);
  gmCloseHandle(p_mapping);

  return p_view ? (gmBinaryData){p_view, (size_t)uiFileSize} : (gmBinaryData){0};
}

void gmBinaryReaderUnmap(gmBinaryData data)
{
  gmUnmapViewOfFile(data.p_data);
}

gmBinaryCursor gmBinaryReaderStart(gmBinaryData data)
{
  return (gmBinaryCursor){data.p_data, data.p_data + data.lSize, false};
}

bool gmBinaryReaderHas(gmBinaryCursor* p_cursor, uint64_t uiBytes)
{
  if (p_cursor->bBad || (uint64_t)(p_cursor->p_end - p_cursor->p_position) < uiBytes)
  {
    p_cursor->bBad = true;
  }

  return !p_cursor->bBad;
}

bool gmBinaryReaderAdvance(gmBinaryCursor* p_cursor, uint64_t uiBytes)
{
  if (!gmBinaryReaderHas(p_cursor, uiBytes))
  {
    return false;
  }

  p_cursor->p_position += uiBytes;
  return true;
}

gmBinaryData gmBinaryReaderTake(gmBinaryCursor* p_cursor, uint64_t uiBytes)
{
  const uint8_t* p_data = p_cursor->p_position;
  return gmBinaryReaderAdvance(p_cursor, uiBytes) ? (gmBinaryData){p_data, (size_t)uiBytes} : (gmBinaryData){0};
}

uint64_t gmBinaryReaderFixed(gmBinaryCursor* p_cursor, uint32_t uiBytes)
{
  uint64_t uiValue = 0;

  if (!gmBinaryReaderHas(p_cursor, uiBytes))
  {
    return 0;
  }

  for (uint32_t ui = 0; ui < uiBytes; ++ui)
  {
    uiValue |= (uint64_t)p_cursor->p_position[ui] << (8 * ui);
  }

  p_cursor->p_position += uiBytes;
  return uiValue;
}

const char* gmBinaryReaderString(gmBinaryCursor* p_cursor)
{
  const uint8_t* p_terminator =
      p_cursor->bBad ? nullptr : findTerminator(p_cursor->p_position, (size_t)(p_cursor->p_end - p_cursor->p_position));

  if (!p_terminator)
  {
    p_cursor->bBad = true;
    return nullptr;
  }

  const char* p_cString = (const char*)p_cursor->p_position;
  p_cursor->p_position  = p_terminator + 1;
  return p_cString;
}

const char* gmBinaryReaderStringAt(gmBinaryData data, uint64_t uiOffset)
{
  if (uiOffset >= data.lSize || !findTerminator(data.p_data + uiOffset, data.lSize - uiOffset))
  {
    return nullptr;
  }

  return (const char*)data.p_data + uiOffset;
}
