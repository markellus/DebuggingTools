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
 * gmDwarfSupport.h - Support for the DWARF debug sections in PE files
 */

#pragma once

#include "gmDebugInfo.h"

/**
 * Looks up a code address in the COFF symbol table and the DWARF .debug_line
 * section of its module. All available information is added to p_location.
 *
 * gmDwarfSupport is not thread-safe, the caller serializes all calls.
 *
 * @param p_cBase     Base address of the loaded module that contains p_address.
 * @param p_wcPath    Path of the module file.
 * @param bIsReturn   True if p_address is a return address and the call
 *                    instruction before it should be looked up, otherwise false.
 * @param p_location  A pointer to the zeroed struct where the result should be stored.
 *
 * @return False if too many modules were looked up since gmDwarfSupportRelease, otherwise true.
 */
bool gmDwarfSupportLookup(const char* p_cBase, const wchar_t* p_wcPath, const void* p_address, bool bIsReturn,
                          gmSourceLocation* p_location);

/**
 * Unmaps all module files and frees their tables.
 */
void gmDwarfSupportRelease();

/**
 * Drops all tables without freeing them.
 */
void gmDwarfSupportForget();
