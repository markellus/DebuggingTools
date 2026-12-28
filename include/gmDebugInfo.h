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
 * gmDebugInfo.h - Maps code addresses to function names and source lines
 */

#pragma once

// STD
#include <stddef.h>
#include <stdint.h>

typedef struct
{
  /**
   * File name of the module that contains the address.
   */
  const wchar_t* p_wcModule;

  /**
   * The address in the module as linked.
   */
  uint64_t uiVirtualAddress;

  /**
   * The (demangled) function name, or nullptr if the module has no symbols or an export before the address
   */
  const char* p_cFunctionName;

  /**
   * Offset of the address from the start of the function in bytes
   */
  uint64_t uiFunctionOffset;

  /**
   * The path to the source code file, or nullptr if the module has no line information for the address
   */
  const char* p_cSourceFile;

  /**
   * The line number in the source code file. This is only valid if p_cSourceFile != nullptr
   */
  uint32_t uiLine;

  /**
   * Storage of p_cFunctionName. Longer names are truncated.
   */
  char p_cFunctionBuffer[512];

  /**
   * Storage of p_cSourceFile. Longer paths are truncated.
   */
  char p_cSourceFileBuffer[260];

  /**
   * Storage of p_wcModule. Longer names are truncated.
   */
  wchar_t p_wcModuleBuffer[256];
} gmSourceLocation;

/**
 * Initializes the debug info parser.
 *
 * @param p_onUnload  TODO brauche ich gerade hier für den Memory-Guard, muss aber verallgemeinert werden weil der
 *                    Crash-Handler das später wahrscheinlich auch braucht
 *
 * @return True if initialization was successful, false if this Windows version does not support it.
 */
bool gmDebugInfoInit(void (*p_onUnload)(const char* p_cBase, size_t lSize));

/**
 * Maps a code address to module, address, function and source line.
 *
 * DWARF and PDB debug information are currently supported.
 *
 * This fails if p_address is in no loaded module, or if more than MAX_MODULES modules were looked up since
 * gmDebugInfoRelease.
 *
 * @param bIsReturn   True if p_address is a return address, so the call instruction before it is looked up. otherwise
 * false.
 * @param p_location  The information retrieved from DWARF or PDB, or invalid if t´he return value is false.
 *
 * @return True if the information could be retrieved, otherwise false.
 */
bool gmDebugInfoLookupAddress(const void* p_address, bool bIsReturn, gmSourceLocation* p_location);

/**
 * Closes all module and PDB files and frees the memory.
 */
void gmDebugInfoRelease();

/**
 * Hack to make lookups possible again if a thread was killed in the middle of one and still holds the lock.
 *
 * This most likely breaks something and should only be used if the process crashed or
 * the final report is being written.
 */
void gmDebugInfoRecover();
