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
 * gmBinaryReader.h - Safe reading of untrusted binary files
 */

#pragma once

// STD
#include <stddef.h>
#include <stdint.h>

/**
 * Read-only mapped file data.
 */
typedef struct
{
  /**
   * The raw file contents, or nullptr if no file is loaded
   */
  const uint8_t* p_data;

  /**
   * The size of p_data
   */
  size_t lSize;
} gmBinaryData;

/**
 * Read position in untrusted data. Reading past p_end sets bBad, after that every read returns 0.
 */
typedef struct
{
  const uint8_t* p_position;
  const uint8_t* p_end;
  bool bBad;
} gmBinaryCursor;

/**
 * Map the whole file in read-only mode. Must be unmapped with gmBinaryReaderUnmap.
 *
 * @return Empty data if the file can not be opened or is empty, otherwise the mapped file.
 */
gmBinaryData gmBinaryReaderMap(const wchar_t* p_wcPath);

/**
 * Unmap a mapped file.
 */
void gmBinaryReaderUnmap(gmBinaryData data);

/**
 * Returns a cursor at the start of data.
 */
gmBinaryCursor gmBinaryReaderStart(gmBinaryData data);

/**
 * Checks that uiBytes can be read, if not bBad is set.
 */
bool gmBinaryReaderHas(gmBinaryCursor* p_cursor, uint64_t uiBytes);

/**
 * Advance the cursor by uiBytes.
 */
bool gmBinaryReaderAdvance(gmBinaryCursor* p_cursor, uint64_t uiBytes);

/**
 * Returns the next uiBytes and advances the cursor.
 */
gmBinaryData gmBinaryReaderTake(gmBinaryCursor* p_cursor, uint64_t uiBytes);

/**
 * Read a little-endian number of uiBytes <= 8 bytes.
 */
uint64_t gmBinaryReaderFixed(gmBinaryCursor* p_cursor, uint32_t uiBytes);

/**
 * Read a zero terminated string. Returns nullptr and sets bBad if it is not terminated before the end.
 */
const char* gmBinaryReaderString(gmBinaryCursor* p_cursor);

/**
 * Returns the zero terminated string at uiOffset of data, or nullptr if it is out of bounds.
 */
const char* gmBinaryReaderStringAt(gmBinaryData data, uint64_t uiOffset);
