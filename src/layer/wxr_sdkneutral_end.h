/* wxr_sdkneutral_end.h - restore the real names after the Windows SDK headers have been included.
 * Companion of wxr_sdkneutral_begin.h; see that file for the full rationale.
 *
 * After this header the WXR code can define and export DllCanUnloadNow, DllGetClassObject,
 * IsApiSetImplemented, GetCurrentPackageFullName, GetCurrentPackageFamilyName and
 * QuerySourceCreateFromKey under their real names, exactly as the MinGW build did.
 *
 * It also restores the "shadowed API" group (FASE 5 / 5.2.3): the SDK's dllimport declarations
 * of the functions that wxrsys.dll re-implements and exports (OpenProcess, CoCreateInstance,
 * GetSystemDirectoryW, the appmodel package APIs, the SCM fakes, ...).  After this header the
 * layer can define them under their real names with __declspec(dllexport), exactly as before -
 * the DLL's export table and the layer's interception behaviour are both unchanged.
 */
#ifndef WXR_SDKNEUTRAL_END_H
#define WXR_SDKNEUTRAL_END_H

#undef DllCanUnloadNow
#undef DllGetClassObject
#undef IsApiSetImplemented
#undef GetCurrentPackageFullName
#undef GetCurrentPackageFamilyName
#undef QuerySourceCreateFromKey

/* ---- the shadowed API group (FASE 5 / 5.2.3) ----
   Gated by the same macro as the #defines in wxr_sdkneutral_begin.h: only the layer
   (which defines WXR_SDKNEUTRAL_SHADOWED) neutralised them. */
#ifdef WXR_SDKNEUTRAL_SHADOWED
#undef OpenProcess
#undef LoadLibraryExA
#undef GetSystemDirectoryW
#undef GetSystemWindowsDirectoryW
#undef WaitForMultipleObjectsEx
#undef CreateWaitableTimerExW
#undef RaiseFailFastException
#undef TerminateProcessOnMemoryExhaustion
#undef SetThreadpoolTimer
#undef QueryInterruptTimePrecise
#undef EnumSystemGeoID
#undef EnumCalendarInfoExEx
#undef EnumTimeFormatsEx
#undef GetCalendarInfoEx
#undef GetLocaleInfoEx

#undef CoCreateInstance
#undef CoCreateInstanceEx
#undef CoGetClassObject
#undef CoCreateFreeThreadedMarshaler
#undef CoMarshalInterface
#undef CoUnmarshalInterface
#undef CoGetMarshalSizeMax
#undef CoGetInterfaceAndReleaseStream
#undef CoMarshalInterThreadInterfaceInStream
#undef CoGetStandardMarshal
#undef CoGetStdMarshalEx
#undef CoWaitForMultipleHandles

#undef OpenSCManagerW
#undef OpenServiceW
#undef CloseServiceHandle
#undef QueryServiceStatus
#undef StartServiceW
#undef SetServiceStatus
#undef RegisterServiceCtrlHandlerExW
#undef GetTokenInformation
#undef RegGetValueW

#undef GetApplicationUserModelId
#undef GetCurrentApplicationUserModelId
#undef GetCurrentPackageId
#undef GetCurrentPackageInfo
#undef GetCurrentPackagePath
#undef GetPackageFamilyName
#undef GetPackageFamilyNameFromToken
#undef GetPackageFullName
#undef GetPackageFullNameFromToken
#undef GetPackageId
#undef GetPackageInfo
#undef GetPackagePath
#undef GetPackagePathByFullName
#undef GetPackagesByPackageFamily
#undef FindPackagesByPackageFamily
#undef GetStagedPackageOrigin
#undef GetStagedPackagePathByFullName
#undef OpenPackageInfoByFullName
#undef OpenPackageInfoByFullNameForUser
#undef ClosePackageInfo
#undef PackageFamilyNameFromFullName
#undef PackageIdFromFullName
#undef PackageNameAndPublisherIdFromFamilyName
#undef AppPolicyGetWindowingModel
#undef AppPolicyGetLifecycleManagement
#undef AppPolicyGetMediaFoundationCodecLoading

#endif /* WXR_SDKNEUTRAL_SHADOWED */

#endif /* WXR_SDKNEUTRAL_END_H */
