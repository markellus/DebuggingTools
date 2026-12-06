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
 * gmLogger.c - Logging to stderr and log file, without heap allocations
 */

#include "gmLogger.h"
#include "gmOSInterface.h"

// STD
#include <stdarg.h>
#include <stdint.h>

/**
 * Capacity of the print format buffer in bytes
 */
constexpr size_t PRINTBUFFER_CAPACITY = 1024;

constexpr uint32_t GENERIC_WRITE_ACCESS       = 0x40000000;
constexpr uint32_t FILE_SHARE_READ_MODE       = 0x00000001;
constexpr uint32_t CREATE_ALWAYS_DISPOSITION  = 2;
constexpr uint32_t FILE_ATTRIBUTE_NORMAL_FLAG = 0x80;
constexpr uint32_t STD_ERROR_HANDLE_ID        = (uint32_t)-12;

/**
 * An optional handle to a log file.
 */
static void* g_p_logFile;

void gmLoggerInit(const gmDebuggingToolsConfig* p_config)
{
  if (!p_config || !p_config->p_wcLogFile)
  {
    return;
  }

  g_p_logFile = gmCreateFileW(p_config->p_wcLogFile, GENERIC_WRITE_ACCESS, FILE_SHARE_READ_MODE,
                              CREATE_ALWAYS_DISPOSITION, FILE_ATTRIBUTE_NORMAL_FLAG);

  if (!g_p_logFile)
  {
    gmLoggerPrint("gmDebuggingTools: cannot open log file %ls\n", p_config->p_wcLogFile);
  }
}

void gmLoggerPrint(const char* p_cFormat, ...)
{
  // Stack allocated buffer for the output.
  char p_cBuffer[PRINTBUFFER_CAPACITY];

  va_list vaList;
  va_start(vaList, p_cFormat);
  int iFormatted = gmVsnprintf(p_cBuffer, PRINTBUFFER_CAPACITY, p_cFormat, vaList);
  va_end(vaList);

  // ntdll returns -1 when the output was truncated
  // We can not dynamically extend this because we don't want to perform any heap allocations.
  if (iFormatted < 0 || (size_t)iFormatted > PRINTBUFFER_CAPACITY)
  {
    iFormatted = PRINTBUFFER_CAPACITY;
  }

  void* p_stderr = gmGetStdHandle(STD_ERROR_HANDLE_ID);

  if (p_stderr)
  {
    gmWriteFile(p_stderr, p_cBuffer, (uint32_t)iFormatted);
  }

  if (g_p_logFile)
  {
    gmWriteFile(g_p_logFile, p_cBuffer, (uint32_t)iFormatted);
  }
}
