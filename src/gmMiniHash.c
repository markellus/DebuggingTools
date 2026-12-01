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
 * gmMiniHash.c - Minimal hash table implementation
 *
 * Uses fibonacci hashing.
 */

#include "gmMiniHash.h"
#include "gmOSInterface.h"

constexpr uint64_t CHAR_BITSIZE            = 8;
constexpr uint32_t GM_ALLOCATION_ALIGNMENT = 16;
constexpr uint64_t ALIGNMENT_SHIFT         = __builtin_ctz(GM_ALLOCATION_ALIGNMENT);
constexpr uint64_t FIBONACCI_HASH          = 0x9E3779B97F4A7C15ull;

/**
 * Returns the approximate index in a hash table for the given pointer address through fibonacci hashing.
 */
static size_t gmHash(const gmHashTable* p_table, const void* p_address)
{
  // Low bits can be dropped because pointers handed out by our allocation functions are aligned to
  // GM_ALLOCATION_ALIGNMENT
  return ((uint64_t)p_address >> ALIGNMENT_SHIFT) * FIBONACCI_HASH >>
         (sizeof(uint64_t) * CHAR_BITSIZE - __builtin_ctzll(p_table->lCapacity));
}

static gmHashEntry* gmHashTableAt(const gmHashTable* p_table, size_t lIndex)
{
  return (gmHashEntry*)((char*)(p_table->p_begin) + p_table->iEntrySize * lIndex);
}

gmHashTable* gmHashtableAllocate(size_t lCapacity, uint16_t iFieldSize)
{
  if (iFieldSize < sizeof(gmHashEntry))
  {
    return nullptr;
  }

  gmHashTable* p_table =
      gmVirtualAlloc(nullptr, sizeof(gmHashTable) + lCapacity * iFieldSize,
                     ALLOCATIONTYPE_MEM_RESERVE | ALLOCATIONTYPE_MEM_COMMIT, PROTECTMODE_PAGE_READWRITE);

  if (!p_table)
  {
    return nullptr;
  }

  p_table->lCapacity  = lCapacity;
  p_table->lCount     = 0;
  p_table->iEntrySize = iFieldSize;
  p_table->p_begin    = (gmHashEntry*)(p_table + 1);

  return p_table;
}

void gmHashtableFree(gmHashTable* p_table)
{
  if (p_table)
  {
    gmVirtualFree(p_table, 0, FREETYPE_MEM_RELEASE);
  }
}

gmHashEntry* gmHashtableFind(const gmHashTable* p_table, const void* p_hash)
{
  if (!p_hash)
  {
    return nullptr;
  }

  for (size_t i = gmHash(p_table, p_hash);; i = (i + 1) & (p_table->lCapacity - 1))
  {
    gmHashEntry* p_hashEntry = gmHashTableAt(p_table, i);

    if (p_hashEntry->p_hash == p_hash)
    {
      return p_hashEntry;
    }
    if (!p_hashEntry->p_hash)
    {
      return nullptr;
    }
  }
}

gmHashEntry* gmHashtableInsert(gmHashTable* p_table, const void* p_hash)
{
  if (!p_hash)
  {
    return nullptr;
  }

  size_t l = gmHash(p_table, p_hash);

  while (gmHashTableAt(p_table, l)->p_hash)
  {
    if (gmHashTableAt(p_table, l)->p_hash == p_hash)
    {
      return gmHashTableAt(p_table, l);
    }

    l = (l + 1) & (p_table->lCapacity - 1);
  }

  if (p_table->lCount >= p_table->lCapacity * 3 / 4)
  {
    return nullptr;
  }

  gmHashEntry* p_entry = gmHashTableAt(p_table, l);
  p_entry->p_hash      = p_hash;

  ++p_table->lCount;
  return p_entry;
}

void gmHashtableErase(gmHashTable* p_table, gmHashEntry* p_entry)
{
  if (!p_entry)
  {
    return;
  }

  size_t l = (size_t)((char*)p_entry - (char*)p_table->p_begin) / p_table->iEntrySize;

  for (size_t j = (l + 1) & (p_table->lCapacity - 1); gmHashTableAt(p_table, j)->p_hash;
       j        = (j + 1) & (p_table->lCapacity - 1))
  {
    const size_t lHome = gmHash(p_table, gmHashTableAt(p_table, j)->p_hash);

    if ((j > l && (lHome <= l || lHome > j)) || (j < l && lHome <= l && lHome > j))
    {
      for (uint16_t i = 0; i < p_table->iEntrySize; ++i)
      {
        ((char*)gmHashTableAt(p_table, l))[i] = ((const char*)gmHashTableAt(p_table, j))[i];
      }
      l = j;
    }
  }

  char* p_cHole = (char*)gmHashTableAt(p_table, l);
  for (uint16_t i = 0; i < p_table->iEntrySize; ++i)
  {
    p_cHole[i] = 0;
  }

  --p_table->lCount;
}
