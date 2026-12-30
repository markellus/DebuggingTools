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
 * gmOSInterface.c - Windows system functions, loaded through gmFunctionLoader
 */

#include "gmOSInterface.h"

#include "gmFunctionLoader.h"

#include <windows.h>
#include <winternl.h>

static typeof(&VirtualAlloc) VirtualAllocOS;
static typeof(&VirtualFree) VirtualFreeOS;
static typeof(&VirtualProtect) VirtualProtectOS;

static typeof(&HeapAlloc) HeapAllocOS;
static typeof(&HeapFree) HeapFreeOS;
static typeof(&HeapReAlloc) HeapReallocOS;
static typeof(&HeapSize) HeapSizeOS;
static typeof(&GetProcessHeaps) GetProcessHeapsOS;
static typeof(&LeaveCriticalSection) LeaveCriticalSectionOS;

static typeof(&CreateFileW) CreateFileWOS;
static typeof(&WriteFile) WriteFileOS;
static typeof(&GetFileSizeEx) GetFileSizeExOS;
static typeof(&CreateFileMappingW) CreateFileMappingWOS;
static typeof(&MapViewOfFile) MapViewOfFileOS;
static typeof(&UnmapViewOfFile) UnmapViewOfFileOS;
static typeof(&CloseHandle) CloseHandleOS;
static typeof(&MultiByteToWideChar) MultiByteToWideCharOS;
static typeof(&WideCharToMultiByte) WideCharToMultiByteOS;
static typeof(&GetStdHandle) GetStdHandleOS;
static typeof(&VirtualQuery) VirtualQueryOS;
static typeof(&AcquireSRWLockExclusive) AcquireSRWLockExclusiveOS;
static typeof(&ReleaseSRWLockExclusive) ReleaseSRWLockExclusiveOS;
static typeof(&TryAcquireSRWLockExclusive) TryAcquireSRWLockExclusiveOS;
static typeof(&GetCurrentThreadId) GetCurrentThreadIdOS;
static typeof(&Sleep) SleepOS;
static typeof(&GetTickCount64) GetTickCount64OS;
static typeof(&RtlCaptureStackBackTrace) RtlCaptureStackBackTraceOS;
static typeof(&RtlLookupFunctionEntry) RtlLookupFunctionEntryOS;
static typeof(&RtlVirtualUnwind) RtlVirtualUnwindOS;
static typeof(&CreateThread) CreateThreadOS;
static typeof(&OpenThread) OpenThreadOS;
static typeof(&SuspendThread) SuspendThreadOS;
static typeof(&ResumeThread) ResumeThreadOS;
static typeof(&GetThreadContext) GetThreadContextOS;
static typeof(&CreateEventW) CreateEventWOS;
static typeof(&SetEvent) SetEventOS;
static typeof(&WaitForSingleObject) WaitForSingleObjectOS;
static typeof(&RaiseException) RaiseExceptionOS;
static typeof(&SetThreadErrorMode) SetThreadErrorModeOS;
static typeof(&NtQueryInformationThread) NtQueryInformationThreadOS;
static typeof(&AddVectoredExceptionHandler) AddVectoredExceptionHandlerOS;
static typeof(&TerminateProcess) TerminateProcessOS;
static typeof(&GetModuleHandleExW) GetModuleHandleExWOS;
static NTSTATUS(NTAPI* LdrRegisterDllNotificationOS)(ULONG, void*, void*, void**);
static NTSTATUS(NTAPI* NtGetNextThreadOS)(HANDLE, HANDLE, ACCESS_MASK, ULONG, ULONG, HANDLE*);
static NTSTATUS(NTAPI* RtlGetVersionOS)(OSVERSIONINFOW*);
static int (*VsnprintfOS)(char*, size_t, const char*, va_list);

void gmOSInterfaceInit()
{
  VirtualAllocOS   = gmFunctionLoaderFind("VirtualAlloc", nullptr);
  VirtualFreeOS    = gmFunctionLoaderFind("VirtualFree", nullptr);
  VirtualProtectOS = gmFunctionLoaderFind("VirtualProtect", nullptr);

  HeapAllocOS   = gmFunctionLoaderFind("HeapAlloc", nullptr);
  HeapFreeOS    = gmFunctionLoaderFind("HeapFree", nullptr);
  HeapReallocOS = gmFunctionLoaderFind("HeapReAlloc", nullptr);
  HeapSizeOS    = gmFunctionLoaderFind("HeapSize", nullptr);

  GetProcessHeapsOS      = gmFunctionLoaderFind("GetProcessHeaps", nullptr);
  LeaveCriticalSectionOS = gmFunctionLoaderFind("LeaveCriticalSection", nullptr);

  CreateFileWOS         = gmFunctionLoaderFind("CreateFileW", nullptr);
  WriteFileOS           = gmFunctionLoaderFind("WriteFile", nullptr);
  GetFileSizeExOS       = gmFunctionLoaderFind("GetFileSizeEx", nullptr);
  CreateFileMappingWOS  = gmFunctionLoaderFind("CreateFileMappingW", nullptr);
  MapViewOfFileOS       = gmFunctionLoaderFind("MapViewOfFile", nullptr);
  UnmapViewOfFileOS     = gmFunctionLoaderFind("UnmapViewOfFile", nullptr);
  CloseHandleOS         = gmFunctionLoaderFind("CloseHandle", nullptr);
  MultiByteToWideCharOS = gmFunctionLoaderFind("MultiByteToWideChar", nullptr);
  WideCharToMultiByteOS = gmFunctionLoaderFind("WideCharToMultiByte", nullptr);
  GetStdHandleOS        = gmFunctionLoaderFind("GetStdHandle", nullptr);
  VsnprintfOS           = gmFunctionLoaderFind("_vsnprintf", nullptr);

  VirtualQueryOS                = gmFunctionLoaderFind("VirtualQuery", nullptr);
  AcquireSRWLockExclusiveOS     = gmFunctionLoaderFind("AcquireSRWLockExclusive", nullptr);
  ReleaseSRWLockExclusiveOS     = gmFunctionLoaderFind("ReleaseSRWLockExclusive", nullptr);
  TryAcquireSRWLockExclusiveOS  = gmFunctionLoaderFind("TryAcquireSRWLockExclusive", nullptr);
  GetCurrentThreadIdOS          = gmFunctionLoaderFind("GetCurrentThreadId", nullptr);
  SleepOS                       = gmFunctionLoaderFind("Sleep", nullptr);
  GetTickCount64OS              = gmFunctionLoaderFind("GetTickCount64", nullptr);
  RtlCaptureStackBackTraceOS    = gmFunctionLoaderFind("RtlCaptureStackBackTrace", nullptr);
  RtlLookupFunctionEntryOS      = gmFunctionLoaderFind("RtlLookupFunctionEntry", "ntdll.dll");
  RtlVirtualUnwindOS            = gmFunctionLoaderFind("RtlVirtualUnwind", "ntdll.dll");
  CreateThreadOS                = gmFunctionLoaderFind("CreateThread", nullptr);
  OpenThreadOS                  = gmFunctionLoaderFind("OpenThread", nullptr);
  SuspendThreadOS               = gmFunctionLoaderFind("SuspendThread", nullptr);
  ResumeThreadOS                = gmFunctionLoaderFind("ResumeThread", nullptr);
  GetThreadContextOS            = gmFunctionLoaderFind("GetThreadContext", nullptr);
  NtGetNextThreadOS             = gmFunctionLoaderFind("NtGetNextThread", "ntdll.dll");
  NtQueryInformationThreadOS    = gmFunctionLoaderFind("NtQueryInformationThread", "ntdll.dll");
  CreateEventWOS                = gmFunctionLoaderFind("CreateEventW", nullptr);
  SetEventOS                    = gmFunctionLoaderFind("SetEvent", nullptr);
  WaitForSingleObjectOS         = gmFunctionLoaderFind("WaitForSingleObject", nullptr);
  RaiseExceptionOS              = gmFunctionLoaderFind("RaiseException", nullptr);
  SetThreadErrorModeOS          = gmFunctionLoaderFind("SetThreadErrorMode", nullptr);
  RtlGetVersionOS               = gmFunctionLoaderFind("RtlGetVersion", "ntdll.dll");
  AddVectoredExceptionHandlerOS = gmFunctionLoaderFind("AddVectoredExceptionHandler", nullptr);
  TerminateProcessOS            = gmFunctionLoaderFind("TerminateProcess", nullptr);
  GetModuleHandleExWOS          = gmFunctionLoaderFind("GetModuleHandleExW", nullptr);
  LdrRegisterDllNotificationOS  = gmFunctionLoaderFind("LdrRegisterDllNotification", "ntdll.dll");
}

void* gmVirtualAlloc(void* p_address, size_t lSize, uint32_t uiAllocationType, uint32_t uiProtect)
{
  if (!VirtualAllocOS)
  {
    return nullptr;
  }

  return VirtualAllocOS(p_address, lSize, uiAllocationType, uiProtect);
}

bool gmVirtualFree(void* p_address, size_t lSize, uint32_t uiFreeType)
{
  if (!VirtualFreeOS)
  {
    return false;
  }

  return VirtualFreeOS(p_address, lSize, uiFreeType);
}

bool gmVirtualProtect(void* p_address, size_t lSize, uint32_t uiNewProtect, uint32_t* p_uiOldProtect)
{
  if (!VirtualProtectOS)
  {
    return false;
  }

  return VirtualProtectOS(p_address, lSize, uiNewProtect, (PDWORD)p_uiOldProtect);
}

void* gmHeapAlloc(void* p_heap, uint32_t uiFlags, size_t lSize)
{
  if (!HeapAllocOS)
  {
    return nullptr;
  }

  return HeapAllocOS(p_heap, uiFlags, lSize);
}

bool gmHeapFree(void* p_heap, uint32_t uiFlags, void* p_memory)
{
  if (!HeapFreeOS)
  {
    return false;
  }

  return HeapFreeOS(p_heap, uiFlags, p_memory);
}

void* gmHeapReAlloc(void* p_heap, uint32_t uiFlags, void* p_memory, size_t lSize)
{
  if (!HeapReallocOS)
  {
    return nullptr;
  }

  return HeapReallocOS(p_heap, uiFlags, p_memory, lSize);
}

size_t gmHeapSize(void* p_heap, uint32_t uiFlags, const void* p_memory)
{
  if (!HeapSizeOS)
  {
    return (size_t)-1;
  }

  return HeapSizeOS(p_heap, uiFlags, p_memory);
}

uint32_t gmGetProcessHeaps(uint32_t uiCapacity, void** p_arrHeaps)
{
  if (!GetProcessHeapsOS)
  {
    return 0;
  }

  return GetProcessHeapsOS(uiCapacity, p_arrHeaps);
}

void gmLeaveCriticalSection(void* p_lock)
{
  if (LeaveCriticalSectionOS)
  {
    LeaveCriticalSectionOS(p_lock);
  }
}

void* gmCreateFileW(const wchar_t* p_wcFileName, uint32_t uiDesiredAccess, uint32_t uiShareMode,
                    uint32_t uiCreationDisposition, uint32_t uiFlagsAndAttributes)
{
  if (!CreateFileWOS)
  {
    return nullptr;
  }

  HANDLE p_file = CreateFileWOS(p_wcFileName, uiDesiredAccess, uiShareMode, nullptr, uiCreationDisposition,
                                uiFlagsAndAttributes, nullptr);

  return p_file == INVALID_HANDLE_VALUE ? nullptr : p_file;
}

bool gmWriteFile(void* p_file, const void* p_buffer, uint32_t uiSize)
{
  if (!WriteFileOS)
  {
    return false;
  }

  DWORD uiWritten = 0;
  return WriteFileOS(p_file, p_buffer, uiSize, &uiWritten, nullptr);
}

bool gmGetFileSizeEx(void* p_file, uint64_t* p_uiSize)
{
  LARGE_INTEGER size;

  if (!GetFileSizeExOS || !GetFileSizeExOS(p_file, &size))
  {
    return false;
  }

  *p_uiSize = (uint64_t)size.QuadPart;
  return true;
}

void* gmCreateFileMappingW(void* p_file, uint32_t uiProtect)
{
  if (!CreateFileMappingWOS)
  {
    return nullptr;
  }

  return CreateFileMappingWOS(p_file, nullptr, uiProtect, 0, 0, nullptr);
}

void* gmMapViewOfFile(void* p_mapping, uint32_t uiDesiredAccess)
{
  if (!MapViewOfFileOS)
  {
    return nullptr;
  }

  return MapViewOfFileOS(p_mapping, uiDesiredAccess, 0, 0, 0);
}

bool gmUnmapViewOfFile(const void* p_view)
{
  if (!UnmapViewOfFileOS)
  {
    return false;
  }

  return UnmapViewOfFileOS(p_view);
}

bool gmCloseHandle(void* p_handle)
{
  if (!CloseHandleOS)
  {
    return false;
  }

  return CloseHandleOS(p_handle);
}

int gmMultiByteToWideChar(uint32_t uiCodePage, const char* p_cText, int iTextLength, wchar_t* p_wcBuffer,
                          int iBufferLength)
{
  if (!MultiByteToWideCharOS)
  {
    return 0;
  }

  return MultiByteToWideCharOS(uiCodePage, 0, p_cText, iTextLength, p_wcBuffer, iBufferLength);
}

int gmWideCharToMultiByte(uint32_t uiCodePage, const wchar_t* p_wcText, int iTextLength, char* p_cBuffer,
                          int iBufferLength)
{
  if (!WideCharToMultiByteOS)
  {
    return 0;
  }

  return WideCharToMultiByteOS(uiCodePage, 0, p_wcText, iTextLength, p_cBuffer, iBufferLength, nullptr, nullptr);
}

void* gmGetStdHandle(uint32_t uiStdHandle)
{
  if (!GetStdHandleOS)
  {
    return nullptr;
  }

  HANDLE p_handle = GetStdHandleOS(uiStdHandle);
  return p_handle == INVALID_HANDLE_VALUE ? nullptr : p_handle;
}

int gmVsnprintf(char* p_cBuffer, size_t lSize, const char* p_cFormat, va_list vaList)
{
  if (!VsnprintfOS)
  {
    return -1;
  }

  return VsnprintfOS(p_cBuffer, lSize, p_cFormat, vaList);
}

size_t gmVirtualQuery(const void* p_address, void* p_info, size_t lInfoSize)
{
  if (!VirtualQueryOS)
  {
    return 0;
  }

  return VirtualQueryOS(p_address, p_info, lInfoSize);
}

void gmAcquireSRWLockExclusive(void* p_lock)
{
  if (AcquireSRWLockExclusiveOS)
  {
    AcquireSRWLockExclusiveOS(p_lock);
  }
}

bool gmTryAcquireSRWLockExclusive(void* p_lock)
{
  if (!TryAcquireSRWLockExclusiveOS)
  {
    return false;
  }

  return TryAcquireSRWLockExclusiveOS(p_lock);
}

void gmReleaseSRWLockExclusive(void* p_lock)
{
  if (ReleaseSRWLockExclusiveOS)
  {
    ReleaseSRWLockExclusiveOS(p_lock);
  }
}

uint32_t gmGetCurrentThreadId()
{
  if (!GetCurrentThreadIdOS)
  {
    return 0;
  }

  return GetCurrentThreadIdOS();
}

void gmSleep(uint32_t uiMilliseconds)
{
  if (SleepOS)
  {
    SleepOS(uiMilliseconds);
  }
}

uint64_t gmGetTickCount64()
{
  if (!GetTickCount64OS)
  {
    return 0;
  }

  return GetTickCount64OS();
}

// noinline is required because otherwise it is uncertain whether the backtrace includes this function or not
__attribute__((noinline)) uint16_t gmCaptureStackBackTrace(uint32_t uiFramesToSkip, uint32_t uiFramesToCapture,
                                                           void** p_arrFrames)
{
  if (!RtlCaptureStackBackTraceOS)
  {
    return 0;
  }

  // volatile is required here to prevent a compiler optimization with O2 or O3
  // that would remove this function from the stack
  volatile uint16_t iFrames = RtlCaptureStackBackTraceOS(uiFramesToSkip + 1, uiFramesToCapture, p_arrFrames, nullptr);
  return iFrames;
}

void* gmRtlLookupFunctionEntry(uint64_t uiAddress, uint64_t* p_uiImageBase)
{
  if (!RtlLookupFunctionEntryOS)
  {
    return nullptr;
  }

  return RtlLookupFunctionEntryOS(uiAddress, p_uiImageBase, nullptr);
}

void gmRtlVirtualUnwind(uint64_t uiImageBase, uint64_t uiAddress, void* p_function, void* p_context)
{
  if (RtlVirtualUnwindOS)
  {
    void* p_handlerData;
    DWORD64 uiFrame;
    RtlVirtualUnwindOS(UNW_FLAG_NHANDLER, uiImageBase, uiAddress, p_function, p_context, &p_handlerData, &uiFrame,
                       nullptr);
  }
}

void* gmCreateThread(void* p_function, void* p_parameter)
{
  if (!CreateThreadOS)
  {
    return nullptr;
  }

  return CreateThreadOS(nullptr, 0, (LPTHREAD_START_ROUTINE)p_function, p_parameter, 0, nullptr);
}

void* gmOpenThread(uint32_t uiDesiredAccess, uint32_t uiThreadId)
{
  if (!OpenThreadOS)
  {
    return nullptr;
  }

  return OpenThreadOS(uiDesiredAccess, FALSE, uiThreadId);
}

void* gmNtGetNextThread(void* p_thread, uint32_t uiDesiredAccess)
{
  HANDLE p_next = nullptr;

  // GetCurrentProcess returns (HANDLE)-1
  if (!NtGetNextThreadOS || NtGetNextThreadOS((HANDLE)(intptr_t)-1, p_thread, uiDesiredAccess, 0, 0, &p_next) < 0)
  {
    return nullptr;
  }

  return p_next;
}

bool gmNtQueryInformationThread(void* p_thread, uint32_t uiInfoClass, void* p_info, uint32_t uiInfoSize)
{
  return NtQueryInformationThreadOS &&
         NtQueryInformationThreadOS(p_thread, (THREADINFOCLASS)uiInfoClass, p_info, uiInfoSize, nullptr) >= 0;
}

bool gmSuspendThread(void* p_thread)
{
  if (!SuspendThreadOS)
  {
    return false;
  }

  return SuspendThreadOS(p_thread) != (DWORD)-1;
}

void gmResumeThread(void* p_thread)
{
  if (ResumeThreadOS)
  {
    ResumeThreadOS(p_thread);
  }
}

bool gmGetThreadContext(void* p_thread, void* p_context)
{
  if (!GetThreadContextOS)
  {
    return false;
  }

  return GetThreadContextOS(p_thread, p_context);
}

void* gmCreateEventW()
{
  if (!CreateEventWOS)
  {
    return nullptr;
  }

  return CreateEventWOS(nullptr, FALSE, FALSE, nullptr);
}

bool gmSetEvent(void* p_event)
{
  if (!SetEventOS)
  {
    return false;
  }

  return SetEventOS(p_event);
}

uint32_t gmWaitForSingleObject(void* p_handle, uint32_t uiMilliseconds)
{
  if (!WaitForSingleObjectOS)
  {
    return WAIT_FAILED;
  }

  return WaitForSingleObjectOS(p_handle, uiMilliseconds);
}

void gmRaiseException(uint32_t uiExceptionCode)
{
  if (RaiseExceptionOS)
  {
    RaiseExceptionOS(uiExceptionCode, EXCEPTION_NONCONTINUABLE, 0, nullptr);
  }
}

void gmSetThreadErrorMode(uint32_t uiMode)
{
  if (SetThreadErrorModeOS)
  {
    SetThreadErrorModeOS(uiMode, nullptr);
  }
}

void gmRtlGetVersion(void* p_version)
{
  if (RtlGetVersionOS)
  {
    RtlGetVersionOS(p_version);
  }
}

bool gmIsDebuggerPresent()
{
  return NtCurrentTeb()->ProcessEnvironmentBlock->BeingDebugged;
}

void* gmAddVectoredExceptionHandler(uint32_t uiFirst, void* p_handler)
{
  if (!AddVectoredExceptionHandlerOS)
  {
    return nullptr;
  }

  return AddVectoredExceptionHandlerOS(uiFirst, p_handler);
}

void gmTerminateCurrentProcess(uint32_t uiExitCode)
{
  if (TerminateProcessOS)
  {
    // (HANDLE)-1 is the pseudo handle GetCurrentProcess returns
    TerminateProcessOS((HANDLE)(intptr_t)-1, uiExitCode);
  }
}

bool gmGetModuleHandleExW(uint32_t uiFlags, const wchar_t* p_wcModuleName, void** p_module)
{
  if (!GetModuleHandleExWOS)
  {
    return false;
  }

  return GetModuleHandleExWOS(uiFlags, p_wcModuleName, (HMODULE*)p_module);
}

bool gmLdrRegisterDllNotification(void* p_callback)
{
  void* p_cookie;
  return LdrRegisterDllNotificationOS && LdrRegisterDllNotificationOS(0, p_callback, nullptr, &p_cookie) >= 0;
}
