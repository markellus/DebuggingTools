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
 * gmPdbSupport.h - Function names and source lines from the PDB files of Visual Studio and clang-cl builds
 */

#pragma once

// STD
#include <stddef.h>
#include <stdint.h>

typedef struct gmPdb gmPdb;

/**
 * Opens the PDB file of the loaded module at p_cBase. for reading the debug symbols.
 *
 * The path the linker wrote into the module is checked first first, then the same file name next to the module.
 * The PDB must have the GUID and age the module was linked with.
 *
 * @return The opened module, or nullptr if the module has no PDB, or no matching PDB is found.
 */
gmPdb* gmPdbSupportOpen(const char* p_cBase, const wchar_t* p_wcModulePath);

/**
 * Unmaps the PDB file.
 */
void gmPdbSupportClose(gmPdb* p_pdb);

/**
 * Finds the function that contains the code at uiRva.
 *
 * @return The function name, or nullptr if the PDB has no function there.
 */
const char* gmPdbSupportFindFunction(gmPdb* p_pdb, uint32_t uiRva, uint32_t* p_uiStartRva);

/**
 * Finds the source line of the code at uiRva.
 *
 * @return The path of the source file, or nullptr if there is no line information.
 */
const char* gmPdbSupportFindLine(gmPdb* p_pdb, uint32_t uiRva, uint32_t* p_uiLine);
