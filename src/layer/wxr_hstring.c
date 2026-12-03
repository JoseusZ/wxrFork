/* wxr_hstring.c - the built-in WinRT string (HSTRING) implementation for Windows 7.
   See wxr_hstring.h for the layout and the rationale.

   Behaviour matches Microsoft's combase.dll (and VxKex's KxCom.dll) closely enough that an HSTRING made
   here can be handed to the real implementation and freed there.  The one deliberate difference is
   WindowsDuplicateString: the layer (src\layer\wxrcompat.inc) implements it as a real COPY, because the
   shared/refcounted version made XAML read freed memory.  We keep the copy semantics.

   These functions are INTERNAL (not exported). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "wxr_hstring.h"

/* The provider lookup itself lives in hs_init() (src\layer\wxrwin8.inc): it searches
   combase -> the Win8/10 API set -> VxKex's KxCom (the Win7 stand-in for combase) and
   falls back to the built-in implementation below.  Do NOT add "wxrsys.dll" to that list:
   this file is compiled INTO wxrsys.dll, so that would resolve the layer's own exported
   wrappers and recurse forever. */

HRESULT WINAPI wxr_hs_builtin_create(LPCWSTR src, UINT32 len, void **out)
{
    WxrHStringAlloc *p;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (len == 0) return S_OK;              /* the empty HSTRING is the NULL HSTRING */
    if (!src) return E_POINTER;
    p = (WxrHStringAlloc *)HeapAlloc(GetProcessHeap(), 0, offsetof(WxrHStringAlloc, data) + ((SIZE_T)len + 1) * sizeof(WCHAR));
    if (!p) return E_OUTOFMEMORY;
    p->header.flags = 0;
    p->header.length = len;
    p->header.padding1 = 0;
    p->header.padding2 = 0;
    p->header.str = p->data;
    p->refcount = 1;
    memcpy(p->data, src, (SIZE_T)len * sizeof(WCHAR));
    p->data[len] = 0;
    *out = (void *)&p->header;
    return S_OK;
}

HRESULT WINAPI wxr_hs_builtin_delete(void *s)
{
    WxrHStringAlloc *p;
    if (!s) return S_OK;
    p = CONTAINING_RECORD((WxrHStringHeader *)s, WxrHStringAlloc, header);
    if (p->header.flags & WXR_HSTRING_REFERENCE_FLAG) return S_OK;   /* not owned: do not free */
    if (InterlockedDecrement(&p->refcount) == 0) HeapFree(GetProcessHeap(), 0, p);
    return S_OK;
}

UINT32 WINAPI wxr_hs_builtin_len(void *s)
{
    if (!s) return 0;
    return ((WxrHStringHeader *)s)->length;
}

PCWSTR WINAPI wxr_hs_builtin_raw(void *s, UINT32 *len)
{
    static const WCHAR empty[1] = { 0 };
    if (len) *len = 0;
    if (!s) return empty;
    if (len) *len = ((WxrHStringHeader *)s)->length;
    return ((WxrHStringHeader *)s)->str;
}
