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
 * gmCompilerSupport.c - Functions that the compiler can add calls to
 */

#include "gmCompilerSupport.h"

// STD
#include <intrin.h>
#include <stddef.h>

void* memcpy(void* p_destination, const void* p_source, size_t lSize)
{
  __movsb(p_destination, p_source, lSize);
  return p_destination;
}

void* memset(void* p_destination, int iValue, size_t lSize)
{
  __stosb(p_destination, (unsigned char)iValue, lSize);
  return p_destination;
}

void* memsetU8(void* p_destination, uint8_t uiValue, size_t lSize)
{
  __stosb(p_destination, uiValue, lSize);
  return p_destination;
}

bool stringCompare(const char* p_cA, const char* p_cB)
{
  while (*p_cA && *p_cA == *p_cB)
  {
    ++p_cA;
    ++p_cB;
  }

  return *p_cA == *p_cB;
}

static void swapElements(char* p_cA, char* p_cB, size_t lSize)
{
  for (size_t l = 0; l < lSize; ++l)
  {
    const char c = p_cA[l];
    p_cA[l]      = p_cB[l];
    p_cB[l]      = c;
  }
}

void arraySort(void* p_array, size_t lCount, size_t lSize, int (*compare)(const void*, const void*))
{
  // heap sort
  char* p_cArray = p_array;

  for (size_t lEnd = lCount, lStart = lCount / 2; lEnd > 1;)
  {
    if (lStart > 0)
    {
      --lStart;
    }
    else
    {
      --lEnd;
      swapElements(p_cArray, p_cArray + lEnd * lSize, lSize);
    }

    for (size_t lRoot = lStart, lChild; (lChild = 2 * lRoot + 1) < lEnd; lRoot = lChild)
    {
      if (lChild + 1 < lEnd && compare(p_cArray + lChild * lSize, p_cArray + (lChild + 1) * lSize) < 0)
      {
        ++lChild;
      }

      if (compare(p_cArray + lRoot * lSize, p_cArray + lChild * lSize) >= 0)
      {
        break;
      }

      swapElements(p_cArray + lRoot * lSize, p_cArray + lChild * lSize, lSize);
    }
  }
}
