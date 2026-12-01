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
 * gmMiniHash.h - Minimal hash table implementation
 */

#pragma once

// STD
#include <stdint.h>

/**
 * Hash table entry
 */
typedef struct
{
  /**
   * The pointer used as a hash
   */
  const void* p_hash;
} gmHashEntry;

typedef struct
{
  /**
   * Total capacity of the hash table
   */
  size_t lCapacity;

  /**
   * Current total count of objects in the table
   */
  size_t lCount;

  /**
   * The size of a table entry
   */
  uint16_t iEntrySize;

  gmHashEntry* p_begin;
} gmHashTable;

/**
 * Allocates an empty hash table. lCapacity must be a power of two and at least 2.
 *
 * If the memory can not be allocated, nullptr is returned.
 */
gmHashTable* gmHashtableAllocate(size_t lCapacity, uint16_t iFieldSize);

/**
 * Frees a hash table allocated by gmHashtableAllocate.
 *
 * Does nothing if p_table is nullptr.
 */
void gmHashtableFree(gmHashTable* p_table);

/**
 * Finds the entry in the hash table for the given hash.
 */
gmHashEntry* gmHashtableFind(const gmHashTable* p_table, const void* p_hash);

/**
 * Inserts the given hash into the hash table, and returns a pointer to the resulting block.
 * If the hash is already in the table, the existing block is returned.
 * Returns nullptr if the table is full or p_hash is nullptr.
 */
gmHashEntry* gmHashtableInsert(gmHashTable* p_table, const void* p_hash);

/**
 * Erases the given entry from the hash table.
 * This invalidates pointers returned by gmHashtableInsert().
 * Does nothing if p_entry is nullptr.
 */
void gmHashtableErase(gmHashTable* p_table, gmHashEntry* p_entry);
