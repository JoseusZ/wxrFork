/* wxr_sdkneutral_begin.h - rename the Windows SDK's declarations of the functions that WXR itself
 * provides, so that MSVC does not report "error C2375: redefinition; different linkage".
 *
 * WHY THIS EXISTS:
 *   The WXR binaries (wxrsys.dll, dcomp.dll, wxrstub.dll) deliberately IMPLEMENT a handful of Windows
 *   entry points that the SDK also declares:
 *     DllCanUnloadNow, DllGetClassObject   - COM server entry points      (um/combaseapi.h)
 *     IsApiSetImplemented                   - api-ms-win-core-apiquery     (um/apiquery2.h)
 *     GetCurrentPackageFullName,
 *     GetCurrentPackageFamilyName           - api-ms-win-appmodel-runtime  (um/appmodel.h)
 *     QuerySourceCreateFromKey              - Windows.Web.Security         (um/windows.web.security.h)
 *
 *   MSVC rejects that with C2375 as soon as the SDK has declared the name in the same translation
 *   unit and the WXR definition carries __declspec(dllexport).  The MinGW build never hit this:
 *   mingw-w64's headers do not declare these names, so the WXR definitions were the only ones.
 *
 * HOW TO USE (the SDK header includes must sit BETWEEN this header and wxr_sdkneutral_end.h):
 *
 *     #include "wxr_sdkneutral_begin.h"
 *     #include <windows.h>
 *     #include <objbase.h>
 *     #include <apiquery2.h>
 *     #include <appmodel.h>
 *     #include "wxr_sdkneutral_end.h"
 *
 *   Only translation units that actually *define* one of the neutralised names need this.
 *   The WXR code afterwards defines and exports the *real* names, so the DLL's export table is
 *   unchanged - only the SDK's internal declaration is redirected to a throw-away alias.
 *
 * ---------------------------------------------------------------------------
 * THE "SHADOWED API" GROUP (added for FASE 5, task 5.2.3)
 * ---------------------------------------------------------------------------
 *   The second group below is larger and subtler than the first.  These are functions that the
 *   SDK declares with __declspec(dllimport) because they live in kernel32/ole32/advapi32/
 *   api-ms-win-*, but that wxrsys.dll deliberately RE-IMPLEMENTS and EXPORTS under the same
 *   name, so that the Win10/11 UWP app running on Windows 7 binds to the layer's version instead
 *   of the Win7 one (OpenProcess with PROCESS_QUERY_LIMITED_INFORMATION semantics, the COM
 *   interposition points, the appmodel package APIs, the SCM fakes CoreMessaging needs, ...).
 *
 *   The SDK declaration is harmless per se, but it makes MSVC report:
 *     C4273  'X': inconsistent DLL linkage
 *     C4028  formal parameter N different from declaration
 *   and it also tells the compiler to call X through the import address table.  The layer EXPECTS
 *   its own export to win for these names: the export table is what the loader binds the target
 *   app's imports to (see src\layer\wxrldr.inc, g_wxr_forced[]).
 *
 *   Neutralising the SDK declaration restores the pre-MSVC (MinGW) situation, which is exactly
 *   what the layer was written against:
 *     - the call inside the layer resolves to the layer's own definition (unchanged behaviour);
 *     - C4273 and C4028 disappear;
 *     - the DLL's EXPORT table is completely unaffected - the names are still exported.
 *
 *   Verified against the built binary: dumpbin /imports shows none of these names in the import
 *   table (they are bound to the local exports), and dumpbin /exports shows them still exported.
 *   The behaviour of every UWP app is therefore unchanged by this change.
 */
#ifndef WXR_SDKNEUTRAL_BEGIN_H
#define WXR_SDKNEUTRAL_BEGIN_H

#define DllCanUnloadNow                WXR_SDKNEUTRAL_DllCanUnloadNow
#define DllGetClassObject              WXR_SDKNEUTRAL_DllGetClassObject
#define IsApiSetImplemented            WXR_SDKNEUTRAL_IsApiSetImplemented
#define GetCurrentPackageFullName      WXR_SDKNEUTRAL_GetCurrentPackageFullName
#define GetCurrentPackageFamilyName    WXR_SDKNEUTRAL_GetCurrentPackageFamilyName
#define QuerySourceCreateFromKey       WXR_SDKNEUTRAL_QuerySourceCreateFromKey

/* ---- the shadowed API group (FASE 5 / 5.2.3) ---------------------------------
   Each name is one the layer re-implements on purpose; see the note above.

   OPT-IN.  This group must only be active in the translation units that actually
   DEFINE one of these names, i.e. the layer (wxrsys).  The other WXR binaries
   (dcomp.dll, wxrstub.dll) include this header too, but they want the REAL Win7
   GetSystemDirectoryW / CoCreateInstance - they do not shadow them.  Neutralising
   the SDK declaration there would leave them with an implicitly declared function
   (C4013) and, worse, would change what they call.

   So the group is gated behind WXR_SDKNEUTRAL_SHADOWED, which only the layer
   defines.  Everything else (the six names above) is unconditional, because every
   WXR binary that includes this header really does define them. */
#ifdef WXR_SDKNEUTRAL_SHADOWED

/* kernel32 */
#define OpenProcess                          WXR_SDKNEUTRAL_OpenProcess
#define LoadLibraryExA                       WXR_SDKNEUTRAL_LoadLibraryExA
#define GetSystemDirectoryW                  WXR_SDKNEUTRAL_GetSystemDirectoryW
#define GetSystemWindowsDirectoryW           WXR_SDKNEUTRAL_GetSystemWindowsDirectoryW
#define WaitForMultipleObjectsEx             WXR_SDKNEUTRAL_WaitForMultipleObjectsEx
#define CreateWaitableTimerExW               WXR_SDKNEUTRAL_CreateWaitableTimerExW
#define RaiseFailFastException               WXR_SDKNEUTRAL_RaiseFailFastException
#define TerminateProcessOnMemoryExhaustion   WXR_SDKNEUTRAL_TerminateProcessOnMemoryExhaustion
#define SetThreadpoolTimer                   WXR_SDKNEUTRAL_SetThreadpoolTimer
#define QueryInterruptTimePrecise            WXR_SDKNEUTRAL_QueryInterruptTimePrecise
#define EnumSystemGeoID                      WXR_SDKNEUTRAL_EnumSystemGeoID
#define EnumCalendarInfoExEx                 WXR_SDKNEUTRAL_EnumCalendarInfoExEx
#define EnumTimeFormatsEx                    WXR_SDKNEUTRAL_EnumTimeFormatsEx
#define GetCalendarInfoEx                    WXR_SDKNEUTRAL_GetCalendarInfoEx
#define GetLocaleInfoEx                      WXR_SDKNEUTRAL_GetLocaleInfoEx

/* ole32 */
#define CoCreateInstance                     WXR_SDKNEUTRAL_CoCreateInstance
#define CoCreateInstanceEx                   WXR_SDKNEUTRAL_CoCreateInstanceEx
#define CoGetClassObject                     WXR_SDKNEUTRAL_CoGetClassObject
#define CoCreateFreeThreadedMarshaler        WXR_SDKNEUTRAL_CoCreateFreeThreadedMarshaler
#define CoMarshalInterface                   WXR_SDKNEUTRAL_CoMarshalInterface
#define CoUnmarshalInterface                 WXR_SDKNEUTRAL_CoUnmarshalInterface
#define CoGetMarshalSizeMax                  WXR_SDKNEUTRAL_CoGetMarshalSizeMax
#define CoGetInterfaceAndReleaseStream       WXR_SDKNEUTRAL_CoGetInterfaceAndReleaseStream
#define CoMarshalInterThreadInterfaceInStream WXR_SDKNEUTRAL_CoMarshalInterThreadInterfaceInStream
#define CoGetStandardMarshal                 WXR_SDKNEUTRAL_CoGetStandardMarshal
#define CoGetStdMarshalEx                    WXR_SDKNEUTRAL_CoGetStdMarshalEx
#define CoWaitForMultipleHandles             WXR_SDKNEUTRAL_CoWaitForMultipleHandles

/* advapi32 */
#define OpenSCManagerW                       WXR_SDKNEUTRAL_OpenSCManagerW
#define OpenServiceW                         WXR_SDKNEUTRAL_OpenServiceW
#define CloseServiceHandle                   WXR_SDKNEUTRAL_CloseServiceHandle
#define QueryServiceStatus                   WXR_SDKNEUTRAL_QueryServiceStatus
#define StartServiceW                        WXR_SDKNEUTRAL_StartServiceW
#define SetServiceStatus                     WXR_SDKNEUTRAL_SetServiceStatus
#define RegisterServiceCtrlHandlerExW        WXR_SDKNEUTRAL_RegisterServiceCtrlHandlerExW
#define GetTokenInformation                  WXR_SDKNEUTRAL_GetTokenInformation
#define RegGetValueW                         WXR_SDKNEUTRAL_RegGetValueW

/* appmodel / apiquery */
#define GetApplicationUserModelId            WXR_SDKNEUTRAL_GetApplicationUserModelId
#define GetCurrentApplicationUserModelId     WXR_SDKNEUTRAL_GetCurrentApplicationUserModelId
#define GetCurrentPackageId                  WXR_SDKNEUTRAL_GetCurrentPackageId
#define GetCurrentPackageInfo                WXR_SDKNEUTRAL_GetCurrentPackageInfo
#define GetCurrentPackagePath                WXR_SDKNEUTRAL_GetCurrentPackagePath
#define GetPackageFamilyName                 WXR_SDKNEUTRAL_GetPackageFamilyName
#define GetPackageFamilyNameFromToken        WXR_SDKNEUTRAL_GetPackageFamilyNameFromToken
#define GetPackageFullName                   WXR_SDKNEUTRAL_GetPackageFullName
#define GetPackageFullNameFromToken          WXR_SDKNEUTRAL_GetPackageFullNameFromToken
#define GetPackageId                         WXR_SDKNEUTRAL_GetPackageId
#define GetPackageInfo                       WXR_SDKNEUTRAL_GetPackageInfo
#define GetPackagePath                       WXR_SDKNEUTRAL_GetPackagePath
#define GetPackagePathByFullName             WXR_SDKNEUTRAL_GetPackagePathByFullName
#define GetPackagesByPackageFamily           WXR_SDKNEUTRAL_GetPackagesByPackageFamily
#define FindPackagesByPackageFamily          WXR_SDKNEUTRAL_FindPackagesByPackageFamily
#define GetStagedPackageOrigin               WXR_SDKNEUTRAL_GetStagedPackageOrigin
#define GetStagedPackagePathByFullName       WXR_SDKNEUTRAL_GetStagedPackagePathByFullName
#define OpenPackageInfoByFullName            WXR_SDKNEUTRAL_OpenPackageInfoByFullName
#define OpenPackageInfoByFullNameForUser     WXR_SDKNEUTRAL_OpenPackageInfoByFullNameForUser
#define ClosePackageInfo                     WXR_SDKNEUTRAL_ClosePackageInfo
#define PackageFamilyNameFromFullName        WXR_SDKNEUTRAL_PackageFamilyNameFromFullName
#define PackageIdFromFullName                WXR_SDKNEUTRAL_PackageIdFromFullName
#define PackageNameAndPublisherIdFromFamilyName WXR_SDKNEUTRAL_PackageNameAndPublisherIdFromFamilyName
#define AppPolicyGetWindowingModel           WXR_SDKNEUTRAL_AppPolicyGetWindowingModel
#define AppPolicyGetLifecycleManagement      WXR_SDKNEUTRAL_AppPolicyGetLifecycleManagement
#define AppPolicyGetMediaFoundationCodecLoading WXR_SDKNEUTRAL_AppPolicyGetMediaFoundationCodecLoading

#endif /* WXR_SDKNEUTRAL_SHADOWED */

#endif /* WXR_SDKNEUTRAL_BEGIN_H */
