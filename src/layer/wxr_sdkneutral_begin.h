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
 */
#ifndef WXR_SDKNEUTRAL_BEGIN_H
#define WXR_SDKNEUTRAL_BEGIN_H

#define DllCanUnloadNow                WXR_SDKNEUTRAL_DllCanUnloadNow
#define DllGetClassObject              WXR_SDKNEUTRAL_DllGetClassObject
#define IsApiSetImplemented            WXR_SDKNEUTRAL_IsApiSetImplemented
#define GetCurrentPackageFullName      WXR_SDKNEUTRAL_GetCurrentPackageFullName
#define GetCurrentPackageFamilyName    WXR_SDKNEUTRAL_GetCurrentPackageFamilyName
#define QuerySourceCreateFromKey       WXR_SDKNEUTRAL_QuerySourceCreateFromKey

#endif /* WXR_SDKNEUTRAL_BEGIN_H */
