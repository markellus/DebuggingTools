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

void gmOSInterfaceInit()
{
  VirtualAllocOS   = gmFunctionLoaderFind("VirtualAlloc");
  VirtualFreeOS    = gmFunctionLoaderFind("VirtualFree");
  VirtualProtectOS = gmFunctionLoaderFind("VirtualProtect");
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
