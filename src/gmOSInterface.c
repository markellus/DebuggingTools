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

static typeof(&VirtualAlloc) VirtualAllocOS;
static typeof(&VirtualFree) VirtualFreeOS;
static typeof(&VirtualProtect) VirtualProtectOS;

static typeof(&HeapAlloc) HeapAllocOS;
static typeof(&HeapFree) HeapFreeOS;
static typeof(&HeapReAlloc) HeapReallocOS;
static typeof(&HeapSize) HeapSizeOS;

static typeof(&CreateFileW) CreateFileWOS;
static typeof(&WriteFile) WriteFileOS;
static typeof(&GetStdHandle) GetStdHandleOS;
static typeof(&VirtualQuery) VirtualQueryOS;
static typeof(&AcquireSRWLockExclusive) AcquireSRWLockExclusiveOS;
static typeof(&ReleaseSRWLockExclusive) ReleaseSRWLockExclusiveOS;
static typeof(&TryAcquireSRWLockExclusive) TryAcquireSRWLockExclusiveOS;
static typeof(&GetCurrentThreadId) GetCurrentThreadIdOS;
static typeof(&Sleep) SleepOS;
static typeof(&GetTickCount64) GetTickCount64OS;
static typeof(&RtlCaptureStackBackTrace) RtlCaptureStackBackTraceOS;
static typeof(&AddVectoredExceptionHandler) AddVectoredExceptionHandlerOS;
static typeof(&TerminateProcess) TerminateProcessOS;
static int (*VsnprintfOS)(char*, size_t, const char*, va_list);

void gmOSInterfaceInit()
{
  VirtualAllocOS   = gmFunctionLoaderFind("VirtualAlloc");
  VirtualFreeOS    = gmFunctionLoaderFind("VirtualFree");
  VirtualProtectOS = gmFunctionLoaderFind("VirtualProtect");

  HeapAllocOS   = gmFunctionLoaderFind("HeapAlloc");
  HeapFreeOS    = gmFunctionLoaderFind("HeapFree");
  HeapReallocOS = gmFunctionLoaderFind("HeapReAlloc");
  HeapSizeOS    = gmFunctionLoaderFind("HeapSize");

  CreateFileWOS  = gmFunctionLoaderFind("CreateFileW");
  WriteFileOS    = gmFunctionLoaderFind("WriteFile");
  GetStdHandleOS = gmFunctionLoaderFind("GetStdHandle");
  VsnprintfOS    = gmFunctionLoaderFind("_vsnprintf");

  VirtualQueryOS                = gmFunctionLoaderFind("VirtualQuery");
  AcquireSRWLockExclusiveOS     = gmFunctionLoaderFind("AcquireSRWLockExclusive");
  ReleaseSRWLockExclusiveOS     = gmFunctionLoaderFind("ReleaseSRWLockExclusive");
  TryAcquireSRWLockExclusiveOS  = gmFunctionLoaderFind("TryAcquireSRWLockExclusive");
  GetCurrentThreadIdOS          = gmFunctionLoaderFind("GetCurrentThreadId");
  SleepOS                       = gmFunctionLoaderFind("Sleep");
  GetTickCount64OS              = gmFunctionLoaderFind("GetTickCount64");
  RtlCaptureStackBackTraceOS    = gmFunctionLoaderFind("RtlCaptureStackBackTrace");
  AddVectoredExceptionHandlerOS = gmFunctionLoaderFind("AddVectoredExceptionHandler");
  TerminateProcessOS            = gmFunctionLoaderFind("TerminateProcess");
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

  return RtlCaptureStackBackTraceOS(uiFramesToSkip + 1, uiFramesToCapture, p_arrFrames, nullptr);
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
