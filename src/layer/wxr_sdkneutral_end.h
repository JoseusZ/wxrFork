/* wxr_sdkneutral_end.h - restore the real names after the Windows SDK headers have been included.
 * Companion of wxr_sdkneutral_begin.h; see that file for the full rationale.
 *
 * After this header the WXR code can define and export DllCanUnloadNow, DllGetClassObject,
 * IsApiSetImplemented, GetCurrentPackageFullName, GetCurrentPackageFamilyName and
 * QuerySourceCreateFromKey under their real names, exactly as the MinGW build did.
 */
#ifndef WXR_SDKNEUTRAL_END_H
#define WXR_SDKNEUTRAL_END_H

#undef DllCanUnloadNow
#undef DllGetClassObject
#undef IsApiSetImplemented
#undef GetCurrentPackageFullName
#undef GetCurrentPackageFamilyName
#undef QuerySourceCreateFromKey

#endif /* WXR_SDKNEUTRAL_END_H */
