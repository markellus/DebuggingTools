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
 * gmOSInterface.h - Windows system functions, loaded through gmFunctionLoader
 */

#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

constexpr uint32_t ALLOCATIONTYPE_MEM_COMMIT  = 0x1000;
constexpr uint32_t ALLOCATIONTYPE_MEM_RESERVE = 0x2000;

constexpr uint32_t FREETYPE_MEM_DECOMMIT = 0x4000;
constexpr uint32_t FREETYPE_MEM_RELEASE  = 0x8000;

constexpr uint32_t PROTECTMODE_PAGE_NOACCESS          = 0x01;
constexpr uint32_t PROTECTMODE_PAGE_READONLY          = 0x02;
constexpr uint32_t PROTECTMODE_PAGE_READWRITE         = 0x04;
constexpr uint32_t PROTECTMODE_PAGE_WRITECOPY         = 0x08;
constexpr uint32_t PROTECTMODE_PAGE_EXECUTE_READWRITE = 0x40;

constexpr uint32_t DESIREDACCESS_GENERIC_READ  = 0x80000000;
constexpr uint32_t DESIREDACCESS_GENERIC_WRITE = 0x40000000;
constexpr uint32_t DESIREDACCESS_FILE_MAP_READ = 0x0004;

constexpr uint32_t SHAREMODE_FILE_SHARE_READ   = 0x01;
constexpr uint32_t SHAREMODE_FILE_SHARE_DELETE = 0x04;

constexpr uint32_t CREATIONDISPOSITION_CREATE_ALWAYS = 2;
constexpr uint32_t CREATIONDISPOSITION_OPEN_EXISTING = 3;

constexpr uint32_t FLAGSANDATTRIBUTES_FILE_ATTRIBUTE_NORMAL = 0x80;

constexpr uint32_t STDHANDLE_STD_ERROR_HANDLE = (uint32_t)-12;

constexpr uint32_t FLAGS_GET_MODULE_HANDLE_EX_FLAG_PIN          = 0x01;
constexpr uint32_t FLAGS_GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS = 0x04;

void gmOSInterfaceInit();

/**
 * VirtualAlloc of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc
 */
void* gmVirtualAlloc(void* p_address, size_t lSize, uint32_t uiAllocationType, uint32_t uiProtect);

/**
 * VirtualFree of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree
 */
bool gmVirtualFree(void* p_address, size_t lSize, uint32_t uiFreeType);

/**
 * VirtualProtect of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualprotect
 */
bool gmVirtualProtect(void* p_address, size_t lSize, uint32_t uiNewProtect, uint32_t* p_uiOldProtect);

/**
 * HeapAlloc of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapalloc
 */
void* gmHeapAlloc(void* p_heap, uint32_t uiFlags, size_t lSize);

/**
 * HeapFree of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapfree
 */
bool gmHeapFree(void* p_heap, uint32_t uiFlags, void* p_memory);

/**
 * HeapReAlloc of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heaprealloc
 */
void* gmHeapReAlloc(void* p_heap, uint32_t uiFlags, void* p_memory, size_t lSize);

/**
 * HeapSize of kernel32. Returns (size_t)-1 on failure.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapsize
 */
size_t gmHeapSize(void* p_heap, uint32_t uiFlags, const void* p_memory);

/**
 * GetProcessHeaps of kernel32. Returns the number of heaps, which can be larger than uiCapacity.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-getprocessheaps
 */
uint32_t gmGetProcessHeaps(uint32_t uiCapacity, void** p_arrHeaps);

/**
 * LeaveCriticalSection of kernel32. p_lock points to a CRITICAL_SECTION.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-leavecriticalsection
 */
void gmLeaveCriticalSection(void* p_lock);

/**
 * CreateFileW of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew
 */
void* gmCreateFileW(const wchar_t* p_wcFileName, uint32_t uiDesiredAccess, uint32_t uiShareMode,
                    uint32_t uiCreationDisposition, uint32_t uiFlagsAndAttributes);

/**
 * GetFileSizeEx of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-getfilesizeex
 */
bool gmGetFileSizeEx(void* p_file, uint64_t* p_uiSize);

/**
 * CreateFileMappingW of kernel32 for the whole file, without a name. Returns nullptr on failure.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-createfilemappingw
 */
void* gmCreateFileMappingW(void* p_file, uint32_t uiProtect);

/**
 * MapViewOfFile of kernel32 for the whole mapping.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile
 */
void* gmMapViewOfFile(void* p_mapping, uint32_t uiDesiredAccess);

/**
 * UnmapViewOfFile of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-unmapviewoffile
 */
bool gmUnmapViewOfFile(const void* p_view);

/**
 * CloseHandle of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-closehandle
 */
bool gmCloseHandle(void* p_handle);

/**
 * MultiByteToWideChar of kernel32, without flags.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar
 */
int gmMultiByteToWideChar(uint32_t uiCodePage, const char* p_cText, int iTextLength, wchar_t* p_wcBuffer,
                          int iBufferLength);

/**
 * WideCharToMultiByte of kernel32, without flags.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-widechartomultibyte
 */
int gmWideCharToMultiByte(uint32_t uiCodePage, const wchar_t* p_wcText, int iTextLength, char* p_cBuffer,
                          int iBufferLength);

/**
 * WriteFile of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-writefile
 */
bool gmWriteFile(void* p_file, const void* p_buffer, uint32_t uiSize);

/**
 * GetStdHandle of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getstdhandle
 */
void* gmGetStdHandle(uint32_t uiStdHandle);

/**
 * _vsnprintf of ntdll.
 */
int gmVsnprintf(char* p_cBuffer, size_t lSize, const char* p_cFormat, va_list vaList);

/**
 * VirtualQuery of kernel32. p_info points to a MEMORY_BASIC_INFORMATION.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualquery
 */
size_t gmVirtualQuery(const void* p_address, void* p_info, size_t lInfoSize);

/**
 * AcquireSRWLockExclusive of kernel32. p_lock points to an SRWLOCK.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-acquiresrwlockexclusive
 */
void gmAcquireSRWLockExclusive(void* p_lock);

/**
 * TryAcquireSRWLockExclusive of kernel32. p_lock points to an SRWLOCK.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-tryacquiresrwlockexclusive
 */
bool gmTryAcquireSRWLockExclusive(void* p_lock);

/**
 * ReleaseSRWLockExclusive of kernel32. p_lock points to an SRWLOCK.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-releasesrwlockexclusive
 */
void gmReleaseSRWLockExclusive(void* p_lock);

/**
 * GetCurrentThreadId of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getcurrentthreadid
 */
uint32_t gmGetCurrentThreadId();

/**
 * Sleep of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleep
 */
void gmSleep(uint32_t uiMilliseconds);

/**
 * GetTickCount64 of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-gettickcount64
 */
uint64_t gmGetTickCount64();

/**
 * RtlCaptureStackBackTrace of ntdll.
 *
 * https://learn.microsoft.com/en-us/windows/win32/debug/capturestackbacktrace
 */
uint16_t gmCaptureStackBackTrace(uint32_t uiFramesToSkip, uint32_t uiFramesToCapture, void** p_arrFrames);

/**
 * RtlLookupFunctionEntry of ntdll. Returns a RUNTIME_FUNCTION.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtllookupfunctionentry
 */
void* gmRtlLookupFunctionEntry(uint64_t uiAddress, uint64_t* p_uiImageBase);

/**
 * RtlVirtualUnwind of ntdll without calling handlers. p_function is a RUNTIME_FUNCTION, p_context points to a CONTEXT.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/winnt/nf-winnt-rtlvirtualunwind
 */
void gmRtlVirtualUnwind(uint64_t uiImageBase, uint64_t uiAddress, void* p_function, void* p_context);

/**
 * CreateThread of kernel32 with default settings. p_function is a LPTHREAD_START_ROUTINE. Returns nullptr on failure.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread
 */
void* gmCreateThread(void* p_function, void* p_parameter);

/**
 * OpenThread of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-openthread
 */
void* gmOpenThread(uint32_t uiDesiredAccess, uint32_t uiThreadId);

/**
 * NtGetNextThread of ntdll for the current process. Returns a new handle to the thread that was created after p_thread,
 * or to the first one if p_thread is nullptr. Returns nullptr after the last one.
 */
void* gmNtGetNextThread(void* p_thread, uint32_t uiDesiredAccess);

/**
 * NtQueryInformationThread of ntdll. uiInfoClass is a THREADINFOCLASS.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryinformationthread
 */
bool gmNtQueryInformationThread(void* p_thread, uint32_t uiInfoClass, void* p_info, uint32_t uiInfoSize);

/**
 * SuspendThread of kernel32. The thread can still run for a moment, until gmGetThreadContext has been called for it.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-suspendthread
 */
bool gmSuspendThread(void* p_thread);

/**
 * ResumeThread of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-resumethread
 */
void gmResumeThread(void* p_thread);

/**
 * GetThreadContext of kernel32. p_context points to a CONTEXT.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadcontext
 */
bool gmGetThreadContext(void* p_thread, void* p_context);

/**
 * CreateEventW of kernel32 without a name. The event is not set.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw
 */
void* gmCreateEventW();

/**
 * SetEvent of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setevent
 */
bool gmSetEvent(void* p_event);

/**
 * WaitForSingleObject of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject
 */
uint32_t gmWaitForSingleObject(void* p_handle, uint32_t uiMilliseconds);

/**
 * RaiseException of kernel32 with EXCEPTION_NONCONTINUABLE and without arguments.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raiseexception
 */
void gmRaiseException(uint32_t uiExceptionCode);

/**
 * SetThreadErrorMode of kernel32.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-setthreaderrormode
 */
void gmSetThreadErrorMode(uint32_t uiMode);

/**
 * RtlGetVersion of ntdll. p_version points to an OSVERSIONINFOW.
 *
 * https://learn.microsoft.com/en-us/windows/win32/devnotes/rtlgetversion
 */
void gmRtlGetVersion(void* p_version);

/**
 * True if a debugger is attached to this process. This is not IsDebuggerPresent from kernel32
 */
bool gmIsDebuggerPresent();

/**
 * AddVectoredExceptionHandler of kernel32. p_handler is a PVECTORED_EXCEPTION_HANDLER.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-addvectoredexceptionhandler
 */
void* gmAddVectoredExceptionHandler(uint32_t uiFirst, void* p_handler);

/**
 * TerminateProcess of kernel32 for the current process.
 */
void gmTerminateCurrentProcess(uint32_t uiExitCode);

/**
 * GetModuleHandleExW of kernel32. p_module points to an HMODULE.
 *
 * https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandleexw
 */
bool gmGetModuleHandleExW(uint32_t uiFlags, const wchar_t* p_wcModuleName, void** p_module);

/**
 * LdrRegisterDllNotification of ntdll. p_callback is a PLDR_DLL_NOTIFICATION_FUNCTION.
 *
 * https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrregisterdllnotification
 */
bool gmLdrRegisterDllNotification(void* p_callback);
