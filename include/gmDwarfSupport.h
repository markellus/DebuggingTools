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

// STD
#include <stddef.h>
#include <stdint.h>

typedef struct gmDwarf gmDwarf;

/**
 * Opens the file of the loaded module at p_cBase for reading DWARF debug symbols.
 *
 * Must be closed it with gmDwarfSupportClose.
 *
 * @return The opened module, or nullptr if the module file can not be read.
 */
gmDwarf* gmDwarfSupportOpen(const char* p_cBase, const wchar_t* p_wcModulePath);

/**
 * Unmaps the module file. p_dwarf is no longer valid after calling this function.
 */
void gmDwarfSupportClose(gmDwarf* p_dwarf);

/**
 * Returns the base address the module was linked for.
 */
uint64_t gmDwarfSupportImageBase(const gmDwarf* p_dwarf);

/**
 * Finds the function that contains the code at uiRva.
 *
 * @return The function name, valid until the next call, or nullptr if there is no symbol before uiRva.
 */
const char* gmDwarfSupportFindFunction(gmDwarf* p_dwarf, uint32_t uiRva, uint32_t* p_uiStartRva);

/**
 * Finds the source line of the code at uiRva.
 *
 * @return The path of the source file, or nullptr if there is no line information.
 */
const char* gmDwarfSupportFindLine(const gmDwarf* p_dwarf, uint32_t uiRva, const char** pp_cDirectory,
                                   uint32_t* p_uiLine);
