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
 * gmDebugSupportCommon.c - Helper functions for the DWARF and PDB support modules
 */

#include "gmDebugSupportCommon.h"

int compareRva(const void* p_vA, const void* p_vB)
{
  const uint32_t uiA = *(const uint32_t*)p_vA;
  const uint32_t uiB = *(const uint32_t*)p_vB;

  return uiA == uiB ? 0 : uiA < uiB ? -1 : 1;
}

int compareLines(const void* p_vA, const void* p_vB)
{
  const gmLineRow* p_a = p_vA;
  const gmLineRow* p_b = p_vB;

  if (p_a->uiRva != p_b->uiRva)
  {
    return p_a->uiRva < p_b->uiRva ? -1 : 1;
  }

  return (p_a->uiFile != NO_FILE) - (p_b->uiFile != NO_FILE);
}

size_t countUpTo(const void* p_array, size_t lCount, size_t lSize, uint32_t uiRva)
{
  size_t lLow  = 0;
  size_t lHigh = lCount;

  while (lLow < lHigh)
  {
    const size_t lMiddle = lLow + (lHigh - lLow) / 2;

    if (*(const uint32_t*)((const char*)p_array + lMiddle * lSize) <= uiRva)
    {
      lLow = lMiddle + 1;
    }
    else
    {
      lHigh = lMiddle;
    }
  }

  return lLow;
}
