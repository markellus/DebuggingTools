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
 * gmDebuggingTools.h - Public header
 *
 * All strings are UTF8 encoded and null terminated.
 */

#pragma once

// STD
#include <stddef.h>
#include <stdint.h>

typedef long NTSTATUS;

/**
 * A single stack entry.
 */
typedef struct
{
  /**
   * The location of the code in memory
   */
  uint64_t ulLocation;

  /**
   * The name of the function. If it is not known, this is the file name of the module, or "?" outside of all modules.
   */
  char* p_cFunctionName;

  /**
   * The offset from the start of the function, or of the module if p_cFunctionName is the name of a module.
   */
  uint32_t uiFunctionOffset;

  /**
   * The corresponding source code file, if available, or nullptr.
   */
  char* p_cSourceLocation;

  /**
   * The corresponding line in the source code file, if available.
   * If p_cSourceLocation is nullptr, this value is invalid.
   */
  uint32_t uiLine;
} gmCrashReportStackEntry;

/**
 * The full stack of a single thread.
 */
typedef struct
{
  /**
   * The native thread ID. This is a HANDLE.
   */
  void* hThread;

  /**
   * The logical thread id.
   */
  uint32_t iThreadID;

  /**
   * True if this is the thread that crashed, otherwise false.
   */
  bool bException;

  /**
   * The name of the thread, if available, otherwise nullptr.
   */
  wchar_t* p_wcThreadName;

  /**
   * An array of stack entries.
   */
  gmCrashReportStackEntry* p_arrStack;

  /**
   * The total stack entry count of p_arrStack
   */
  uint16_t iStackEntryCount;

} gmCrashReportStack;

/**
 * A loaded module at the time of the crash.
 */
typedef struct
{
  /**
   * The name of the mpodule
   */
  const char* p_cName;

  /**
   * The full path to the module in the file system
   */
  const char* p_cPath;

  /**
   * The module version as string (Major.Minor.Build.Revision).
   */
  const char* p_cVersion;
} gmCrashReportModuleEntry;

/**
 * Information about a crash. It is only valid until the callback function returns.
 * Strings are "?" if the information is not available, unless their description says nullptr.
 */
typedef struct
{
  /**
   * The command line arguments this process was started with.
   */
  char* p_cCommandLine;

  /**
   * The operating system version
   */
  char* p_cOSVersion;

  /**
   * The operating system exception code as hex-string (0x...)
   */
  char* p_cExceptionCode;

  /**
   * The operating system exception description
   */
  char* p_cExceptionDescription;

  /**
   * The name of the module in which the crash ocurred.
   */
  char* p_cExceptionModule;

  /**
   * The stack address where the exception ocurred.
   */
  char* p_cExceptionAddress;

  /**
   * An array of all loaded modules at the time of the crash.
   */
  gmCrashReportModuleEntry* p_arrModules;

  /**
   * The total module count of p_arrModules.
   */
  uint16_t iModuleEntryCount;

  /**
   * An array of stacks, one per thread that existed at the time of the crash. The crashed thread is the first one, the
   * thread of the crash handler is not included.
   */
  gmCrashReportStack* p_arrStacks;

  /**
   * The total stack count of p_arrStacks.
   */
  uint16_t iStacksCount;
} gmCrashReport;

/**
 * Definition for a callback function called right after a crash, but before the crash handler does anything.
 *
 * It runs on the thread of the crash handler while all other threads still run, except for the crashed one. That thread
 * keeps all its locks, so do not wait for one of them. The heap can be damaged, so do not allocate memory.
 */
typedef void((*gmFunctionPreHandleCrash)());

/**
 * Definition for a callback function to send the crash report somewhere.
 *
 * It runs on the thread of the crash handler while all other threads are paused, so it must not wait for them or for a
 * lock that one of them can have. Allocating memory, writing files and starting processes is safe, even if the heap is
 * damaged. If the crash happened while a DLL was being loaded, new threads do not start, so do not wait for them. And
 * if the main thread does not respond because it hangs while loading a DLL, starting a process hangs, too. So save the
 * report to a file before anything else.
 *
 * The process ends when this function returns. The exit code is the exception code.
 */
typedef void((*gmFunctionHandleCrash)(const gmCrashReport*));

typedef enum
{
  eProtectOverflow,
  eProtectUnderflow,
  eLeaksOnly
} gmMemoryGuardMode;

typedef enum
{
  eNone              = 0,
  eMemoryGuard       = 1,
  eCrashHandler      = 2,
  eDeadlockDetection = 4,
  eAll               = 7
} gmDebuggingTools;

typedef struct
{
  gmDebuggingTools eTools;
  const wchar_t* p_wcLogFile;
  gmMemoryGuardMode enumGuardMode;

  /**
   * May be nullptr.
   */
  gmFunctionPreHandleCrash p_funcHandlePreCrash;

  /**
   * Required for eCrashHandler and eDeadlockDetection.
   */
  gmFunctionHandleCrash p_funcHandleCrash;
} gmDebuggingToolsConfig;

/**
 * Custom error codes
 */

// No response from the main thread
constexpr NTSTATUS STATUS_CRASHHANDLER_PAINTTIMEOUT = ((NTSTATUS)0xE3EFAC01);
// App requested crash after non-recoverable error
constexpr NTSTATUS STATUS_CRASHHANDLER_CONTROLLEDCRASH = ((NTSTATUS)0xE3EFAC05);

/**
 * Returns the API version.
 */
int gmDebuggingToolsVersion();

/**
 * Initialises the debugging tools with the given configuration. This must be called once at startup.
 * The DLL then stays loaded until the process ends, even after FreeLibrary, and further calls do nothing.
 *
 * @param A pointer to the configuration. The caller does not have to keep this object.
 */
void gmDebuggingToolsInit(const gmDebuggingToolsConfig* p_config);

/**
 * Starts a scoped memory analysis. This only works if the memory guard has been enabled in gmDebuggingToolsInit();
 *
 * Call gmDebuggingToolsStopScopedMemoryAnalysis() later to stop the analysis and print a report.
 */
void gmDebuggingToolsStartScopedMemoryAnalysis();

/**
 * Stops an ongoing memory analysis. This only works if the memory guard has been enabled in gmDebuggingToolsInit();
 */
void gmDebuggingToolsStopScopedMemoryAnalysis();

/**
 * Registers a custom exit code. The process can then raise an exception with this code, and the information will
 * appear in gmCrashReport.p_cExceptionCode and gmCrashReport.p_cExceptionDescription.
 *
 * @param p_cDescription Is copied. Everything after 255 bytes is cut off.
 */
void gmDebuggingToolsRegisterCustomExitCode(NTSTATUS iCode, const char* p_cDescription);

/**
 * If deadlock detection is enabled, the main thread loop of a GUI process must call this function once per loop to
 * signal that it is still active.
 *
 * The time starts with the first call. After 10 seconds without a further call, the process counts as crashed as
 * soon as the stack of the main thread is unchanged for 5 seconds.
 *
 * This only works if deadlock detection the has been enabled in gmDebuggingToolsInit();
 */
void gmDebuggingToolsPing();

/**
 * Triggers a crash with the given exception code.
 * This can be used to let an app crash immediately when an unrecoverable error occurs that will always lead to a
 * crash later. Letting an app crash this way makes finding the culprit easier.
 */
void gmDebuggingToolsTriggerCrash(NTSTATUS iExceptionCode);