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
 * gmCompilerSupport.h - Functions that the compiler can add calls to
 *
 * gcc calls memcpy and memset for large struct copies and
 * initializations, even in freestanding code.
 * We link no C runtime, so we have to provide them.
 */

#pragma once

// STD
#include <stdint.h>

void* memcpy(void* p_destination, const void* p_source, size_t lSize);
void* memset(void* p_destination, int iValue, size_t lSize);

void* memsetU8(void* p_destination, uint8_t uiValue, size_t lSize);

/**
 * Compares two zero terminated strings.
 */
bool stringCompare(const char* p_cA, const char* p_cB);

/**
 * Sort an array with a given comparator function.
 */
void arraySort(void* p_array, size_t lCount, size_t lSize, int (*compare)(const void*, const void*));
