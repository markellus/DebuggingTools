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
 * gmFunctionLoader.h - Loading required system functions through PE parsing
 */

#pragma once

// STD
#include <stddef.h>
#include <stdint.h>

/**
 * Size of the code that gmFunctionLoaderRedirect replaces.
 */
constexpr size_t FUNCTION_START_SIZE = 14;

/**
 * Search through the export tables of loaded modules to find the function with the given name.
 *
 * This should work regardless of the Windows version and which module actually provides the function.
 *
 * @param p_cModule The module name where to search for the function, or nullptr to search through all modules,
 *                  in which case the first module that has the function is used.
 *
 * @return The function that has been found, or nullptr if no function with this name exists.
 */
void* gmFunctionLoaderFind(const char* p_cName, const char* p_cModule);

/**
 * Like gmFunctionLoaderFind, for the module that is loaded at p_cBase.
 */
void* gmFunctionLoaderFindAt(const char* p_cName, const char* p_cBase);

/**
 * Replace all entríes in the import table of the loaded module p_cModule (file name like "msvcrt.dll")
 * that are pointing to p_target with p_hook.
 *
 * The entries are matched by address, because a module can import the same function through
 * kernel32, kernelbase or api-ms-win-*.
 *
 * @return The number of patched entries, or 0 if the module is not loaded or does not import p_target.
 */
uint32_t gmFunctionLoaderPatch(const char* p_cModule, const void* p_target, void* p_hook);

/**
 * Overwrite the start of p_function with a jump to p_hook. Unlike with gmFunctionLoaderPatch, this affects all callers
 * in all modules, also those in the module of p_function. In return, the original function can not be called any more.
 *
 * No other thread may run the start of the function meanwhile.
 *
 * @param p_original Receives the FUNCTION_START_SIZE bytes that were replaced, may be nullptr. If the function is
 *                   restored from it with gmFunctionLoaderRestore, it can be called again.
 *
 * @return True if the start of p_function was overwritten, otherwise false.
 */
bool gmFunctionLoaderRedirect(void* p_function, void* p_hook, void* p_original);

/**
 * Undo gmFunctionLoaderRedirect.
 */
void gmFunctionLoaderRestore(void* p_function, const void* p_original);

/**
 * Call p_callback with base address, size in bytes, full path and path length of every loaded module.
 *
 * @warning This crashes if another thread unloads a module meanwhile.
 */
void gmFunctionLoaderForEachModule(void (*p_callback)(const char* p_cBase, size_t lSize, const wchar_t* p_wcPath,
                                                      size_t lPathLength));
