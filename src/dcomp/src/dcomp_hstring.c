/* dcomp_hstring.c - the WinRT string API for dcomp.dll, resolved at run time.

   WHY THIS FILE EXISTS:
     The original (MinGW) build of dcomp.dll statically imported api-ms-win-core-winrt-string-l1-1-0.dll
     to get WindowsCreateString / WindowsDeleteString / WindowsGetStringRawBuffer.  That API set only
     exists on Windows 8 and later, so on Windows 7 SP1 the DLL could not even be loaded (error 127,
     ERROR_PROC_NOT_FOUND) - dcomp.dll is loaded by XAML, so the whole application failed.

     Here the three functions are resolved at run time instead:
        1. wxrsys.dll                              - the WXR compatibility layer (it exports them too)
        2. kxcom.dll                               - VxKex's stand-in for combase.dll on Windows 7
        3. combase.dll                             - the real thing (Windows 8+)
        4. api-ms-win-core-winrt-string-l1-1-0.dll - the Windows 8/10 API set
        5. the built-in implementation below       - bare Windows 7 without VxKex

     The real providers come FIRST so that on Windows 10 the HSTRINGs dcomp.dll hands out are produced
     by Microsoft's own combase.dll and are therefore accepted by every other WinRT component in the
     process.  The built-in is only a last resort.

   THE BUILT-IN LAYOUT (verified against three independent implementations):
     offset 0x00  UINT32 flags        (bit0 = "reference": the buffer is not owned by the HSTRING)
     offset 0x04  UINT32 length       (in WCHARs, not counting the terminating NUL)
     offset 0x08  UINT32 padding
     offset 0x0C  UINT32 padding
     offset 0x10  const WCHAR *str    (points at the inline buffer that follows the header)
     offset 0x18  LONG   refcount
     offset 0x1C  WCHAR  data[1]      (inline, NUL terminated; data[length] == 0)

   Sources of that layout: Microsoft's combase.dll, Wine's dlls/combase/string.c and VxKex's
   01-Extended DLLs/KxCom/winrt.c.  It is also exactly sizeof(HSTRING_HEADER) from the SDK's
   <hstring.h> on x64 (24 bytes), so the HSTRINGs are binary compatible with the real ones.

   NOT EXPORTED: none of these names appears in dcomp.def, and none of them is marked
   __declspec(dllexport).  dcomp.dll therefore keeps exactly the 44 exports of the original build. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "winstring.h"

/* the private layout; must not be confused with the SDK's opaque HSTRING handle */
#define DC_HS_REFERENCE_FLAG 1u

typedef struct DcHStringHeader {
    UINT32 flags;
    UINT32 length;
    UINT32 padding1;
    UINT32 padding2;
    const WCHAR *str;
} DcHStringHeader;

typedef struct DcHStringAlloc {
    DcHStringHeader header;   /* 24 bytes on x64 */
    volatile LONG refcount;
    WCHAR data[1];            /* inline, NUL terminated */
} DcHStringAlloc;

/* the resolved provider */
typedef HRESULT (WINAPI *PFN_create)(LPCWSTR, UINT32, HSTRING *);
typedef HRESULT (WINAPI *PFN_delete)(HSTRING);
typedef UINT32  (WINAPI *PFN_len)(HSTRING);
typedef PCWSTR  (WINAPI *PFN_raw)(HSTRING, UINT32 *);

static PFN_create g_create;
static PFN_delete g_delete;
static PFN_len    g_len;
static PFN_raw    g_raw;
static volatile LONG g_resolving;

/* the built-in implementation */
static HRESULT WINAPI dc_hs_builtin_create(LPCWSTR src, UINT32 len, HSTRING *out)
{
    DcHStringAlloc *a;
    if (!out) return E_INVALIDARG;
    *out = NULL;
    if (len == 0) return S_OK;            /* the empty HSTRING is NULL */
    if (!src) return E_POINTER;
    a = (DcHStringAlloc *)HeapAlloc(GetProcessHeap(), 0, sizeof(DcHStringAlloc) + (SIZE_T)len * sizeof(WCHAR));
    if (!a) return E_OUTOFMEMORY;
    a->header.flags = 0;
    a->header.length = len;
    a->header.padding1 = 0;
    a->header.padding2 = 0;
    a->header.str = a->data;
    a->refcount = 1;
    memcpy(a->data, src, (SIZE_T)len * sizeof(WCHAR));
    a->data[len] = 0;
    *out = (HSTRING)&a->header;
    return S_OK;
}

static HRESULT WINAPI dc_hs_builtin_delete(HSTRING s)
{
    DcHStringAlloc *a;
    if (!s) return S_OK;
    a = (DcHStringAlloc *)CONTAINING_RECORD(s, DcHStringAlloc, header);
    if (a->header.flags & DC_HS_REFERENCE_FLAG) return S_OK;   /* not owned: do not free */
    if (InterlockedDecrement(&a->refcount) == 0) HeapFree(GetProcessHeap(), 0, a);
    return S_OK;
}

static UINT32 WINAPI dc_hs_builtin_len(HSTRING s)
{
    DcHStringAlloc *a;
    if (!s) return 0;
    a = (DcHStringAlloc *)CONTAINING_RECORD(s, DcHStringAlloc, header);
    return a->header.length;
}

static PCWSTR WINAPI dc_hs_builtin_raw(HSTRING s, UINT32 *len)
{
    DcHStringAlloc *a;
    if (!s) { if (len) *len = 0; return L""; }
    a = (DcHStringAlloc *)CONTAINING_RECORD(s, DcHStringAlloc, header);
    if (len) *len = a->header.length;
    return a->header.str;
}

/* Resolve the provider once.  GetModuleHandleA is tried first, so that we never pull in a *different*
   copy of a DLL that happens to have the same name than the one the process is already using. */
static void dc_hs_resolve(void)
{
    static const char *const mods[] = {
        "wxrsys.dll",
        "kxcom.dll",
        "combase.dll",
        "api-ms-win-core-winrt-string-l1-1-0.dll"
    };
    int i;
    if (g_create && g_raw) return;                 /* already resolved */
    if (InterlockedCompareExchange(&g_resolving, 1, 0)) {
        /* another thread is resolving: wait for it, then use what it found */
        while (g_resolving != 2) Sleep(0);
        return;
    }
    for (i = 0; i < 4; i++) {
        HMODULE m = GetModuleHandleA(mods[i]);
        if (!m) m = LoadLibraryA(mods[i]);
        if (!m) continue;
        /* GetProcAddress returns FARPROC.  Casting it straight to a function pointer with a
           different signature makes MSVC emit C4113/C4047, so the conversion goes through
           void* first - that is the standard-sanctioned way to launder a FARPROC. */
        g_create = (PFN_create)(void *)GetProcAddress(m, "WindowsCreateString");
        g_delete = (PFN_delete)(void *)GetProcAddress(m, "WindowsDeleteString");
        g_len    = (PFN_len)(void *)GetProcAddress(m, "WindowsGetStringLen");
        g_raw    = (PFN_raw)(void *)GetProcAddress(m, "WindowsGetStringRawBuffer");
        if (g_create && g_raw) break;               /* a usable provider */
        /* NB: these four assignments are deliberately NOT chained.  A chained
           "g_create = g_delete = g_len = g_raw = NULL;" makes MSVC compare the four
           function-pointer types against each other and emit C4113/C4047/C4057; GCC and
           MinGW accept the chain silently, so this only shows up in the MSVC build. */
        g_create = NULL;
        g_delete = NULL;
        g_len    = NULL;
        g_raw    = NULL;
    }
    InterlockedExchange(&g_resolving, 2);
}

HRESULT WINAPI WindowsCreateString(LPCWSTR sourceString, UINT32 length, HSTRING *string)
{
    dc_hs_resolve();
    if (g_create) return g_create(sourceString, length, string);
    return dc_hs_builtin_create(sourceString, length, string);
}

HRESULT WINAPI WindowsDeleteString(HSTRING string)
{
    dc_hs_resolve();
    if (g_delete) return g_delete(string);
    return dc_hs_builtin_delete(string);
}

UINT32 WINAPI WindowsGetStringLen(HSTRING string)
{
    dc_hs_resolve();
    if (g_len) return g_len(string);
    return dc_hs_builtin_len(string);
}

PCWSTR WINAPI WindowsGetStringRawBuffer(HSTRING string, UINT32 *length)
{
    dc_hs_resolve();
    if (g_raw) return g_raw(string, length);
    return dc_hs_builtin_raw(string, length);
}
