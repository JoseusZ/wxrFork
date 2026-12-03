#ifndef WXR_WINSTRING_H
#define WXR_WINSTRING_H
/* winstring.h - the WinRT string API, as dcomp.dll needs it.

   WHY THIS LOCAL SHIM EXISTS:
     The original (MinGW) build used MinGW's own <winstring.h>.  The Windows SDK that ships with Visual
     Studio does NOT contain a winstring.h (the types live in <hstring.h> inside the SDK's "winrt" folder,
     which is not on the default include path), so we declare what we use here and include the SDK's
     hstring.h for the HSTRING / HSTRING_HEADER / HSTRING_BUFFER types.

   Windows 7 NOTE:
     These functions live in combase.dll (Windows 8+) or the api-ms-win-core-winrt-string-l1-1-0.dll API
     set (Windows 8/10).  NEITHER EXISTS ON WINDOWS 7 SP1, so dcomp.dll must not statically import them -
     it would fail to load with error 127 before a single line of its own code ran.  The original MinGW
     build did statically import the API set and was therefore unusable on Windows 7.
     Here they are resolved at run time instead (see dcomp_hstring.c): first from a real provider
     (wxrsys.dll / kxcom.dll / combase.dll / the API set), and otherwise from a built-in implementation
     that uses the same binary layout, so a bare Windows 7 without VxKex still works. */
#include <hstring.h>   /* HSTRING, HSTRING_HEADER, HSTRING_BUFFER (SDK "winrt" folder) */

#ifdef __cplusplus
extern "C" {
#endif

/* the WinRT string API */
HRESULT WINAPI WindowsCreateString(LPCWSTR sourceString, UINT32 length, HSTRING *string);
HRESULT WINAPI WindowsDeleteString(HSTRING string);
UINT32  WINAPI WindowsGetStringLen(HSTRING string);
PCWSTR  WINAPI WindowsGetStringRawBuffer(HSTRING string, UINT32 *length);

#ifdef __cplusplus
}
#endif

#endif /* WXR_WINSTRING_H */
