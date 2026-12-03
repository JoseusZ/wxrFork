/* wxr_hstring.h - WinRT string (HSTRING) support for the WXR binaries.
   WHY THIS EXISTS (Windows 7 SP1 target):
     The WinRT string API (WindowsCreateString & friends) lives in combase.dll from Windows 8 on, and in
     api-ms-win-core-winrt-string-l1-1-0.dll on Windows 8/10.  Neither exists on Windows 7 SP1, so a binary
     that *statically imports* the API set cannot even be loaded there (error 127, ERROR_PROC_NOT_FOUND).
     The original MinGW build of dcomp.dll did exactly that: it imported api-ms-win-core-winrt-string-l1-1-0.dll
     and therefore could not load on Win7.

   The layout below is the one Microsoft's combase uses and the one VxKex's KxCom.dll reproduces
   (i486/VxKex, 01-Extended DLLs/KxCom/winrt.c):

        offset 0x00  UINT32 flags        (bit0 = "reference": the buffer is not owned by the HSTRING)
        offset 0x04  UINT32 length       (in WCHARs, not counting the terminating NUL)
        offset 0x08  UINT32 padding
        offset 0x0C  UINT32 padding
        offset 0x10  const WCHAR *str    (points at the inline buffer that follows the header)
        offset 0x18  LONG   refcount
        offset 0x1C  WCHAR  data[1]      (inline, NUL terminated; data[length] == 0)

   HSTRING_HEADER is 24 bytes on x64, which matches sizeof(HSTRING_HEADER) from the SDK's <hstring.h>
   (union { PVOID Reserved1; char Reserved2[24]; } Reserved), so an HSTRING produced here is binary
   compatible with one produced by the real combase.dll / KxCom.dll.

   THIS FILE IS INTERNAL.  The functions are deliberately NOT exported: dcomp.def must keep exactly the
   44 exports of the original build. */
#ifndef WXR_HSTRING_H
#define WXR_HSTRING_H

#include <windows.h>
#include <stddef.h>   /* offsetof */

/* The SDK's <hstring.h> declares HSTRING / HSTRING_HEADER / HSTRING_BUFFER.  It lives in the SDK's
   "winrt" subfolder, which is NOT on cl's default include path, so the projects that use this header
   add $(WindowsSDK_IncludeDir)\winrt to AdditionalIncludeDirectories.  */
#include <hstring.h>

/* the "HSTRING" of the SDK is a DECLARE_HANDLE-style opaque pointer; we need the concrete layout, so we
   define our own private structs instead of relying on the SDK's hstring.h (which is not on the default
   include path and does not declare the Windows*String prototypes anyway). */
#define WXR_HSTRING_REFERENCE_FLAG 1u
#define WXR_HSTRING_BUFFER_FLAG    2u   /* the allocation is an HSTRING_BUFFER handed to WindowsPromoteStringBuffer */

typedef struct WxrHStringHeader {
    UINT32 flags;
    UINT32 length;
    UINT32 padding1;
    UINT32 padding2;
    const WCHAR *str;
} WxrHStringHeader;

typedef struct WxrHStringAlloc {
    WxrHStringHeader header;   /* 24 bytes on x64 */
    volatile LONG refcount;
    WCHAR data[1];             /* inline, NUL terminated */
} WxrHStringAlloc;

/* the public WinRT string API, resolved at run time from the real provider when there is one */
typedef HRESULT (WINAPI *PFN_create)(LPCWSTR, UINT32, HSTRING *);
typedef HRESULT (WINAPI *PFN_delete)(HSTRING);
typedef UINT32  (WINAPI *PFN_len)(HSTRING);
typedef PCWSTR  (WINAPI *PFN_raw)(HSTRING, UINT32 *);

/* The provider lookup lives in hs_init() (src\layer\wxrwin8.inc): combase -> the Win8/10 API
   set -> VxKex's KxCom (the Win7 stand-in for combase), falling back to the built-in
   implementation below when none of them exists.  Do NOT add "wxrsys.dll" to that list:
   this header is included by the layer itself, so that would resolve the layer's own
   exported wrappers and recurse forever. */

/* The built-in implementation (Wine/KxCom layout).  Always available; used when no provider was found.

   NOTE on the parameter types: the layer addresses HSTRINGs through the untyped "HS" alias
   (void *), because the *exported* WindowsTrimStringStart / WindowsTrimStringEnd have a
   void*-based ABI that must not change.  The built-in functions therefore use "void **" as
   well, so that assigning them to the layer's PWCS / PGRB / PWDS function-pointer types is an
   exact type match rather than a cross-cast.  The ABI is identical either way (an HSTRING is an
   opaque handle pointer), but keeping the types identical lets the compiler verify the
   signature instead of silently reinterpreting it. */
HRESULT WINAPI wxr_hs_builtin_create(LPCWSTR src, UINT32 len, void **out);
HRESULT WINAPI wxr_hs_builtin_delete(void *s);
UINT32  WINAPI wxr_hs_builtin_len(void *s);
PCWSTR  WINAPI wxr_hs_builtin_raw(void *s, UINT32 *len);

#endif /* WXR_HSTRING_H */
