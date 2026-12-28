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
 * gmDebugSupportCommon.h - Helper functions for the DWARF and PDB support modules
 */

#pragma once

// STD
#include <stdint.h>

/**
 * File of a gmLineRow that is the end of a line table, or code without a source line
 */
constexpr uint32_t NO_FILE = 0xFFFFFFFF;

/**
 * One row of a line table.
 */
typedef struct
{
  uint32_t uiRva;
  uint32_t uiLine;

  /**
   * NO_FILE, or a number from which the reader of the debug information gets the file name
   */
  uint32_t uiFile;
} gmLineRow;

/**
 * Comparator for arraySort().
 *
 * Order elements that start with their RVA.
 */
int compareRva(const void* p_vA, const void* p_vB);

/**#
 * Comparator for arraySort().
 *
 * Order gmLineRows by RVA.
 */
int compareLines(const void* p_vA, const void* p_vB);

/**
 * Returns the number of elements with an RVA <= uiRva, in a sorted array of elements that start with their RVA.
 */
size_t countUpTo(const void* p_array, size_t lCount, size_t lSize, uint32_t uiRva);