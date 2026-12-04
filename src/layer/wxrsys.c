/* wxrsys.c - user-mode implementations of Windows 8/10 system functions that Microsoft's real WinRT/XAML DLLs
   import and that Windows 7 (+VxKex) lacks, and the loader layer that runs those DLLs (wxrldr.inc). x64 only.
   Honest rules: nothing silently pretends to work.  Real implementations are marked [impl]; the rest are [stub]
   and log every call (wxrsys.log next to the process exe) so we learn which ones matter. */
#define WIN32_LEAN_AND_MEAN
/* The SDK declares DllCanUnloadNow / DllGetClassObject / IsApiSetImplemented /
   GetCurrentPackage*Name / QuerySourceCreateFromKey; wxrsys.dll provides its own versions of them
   (that is the whole point of the layer), so the SDK declarations are renamed out of the way.

   WXR_SDKNEUTRAL_SHADOWED additionally neutralises the SDK declarations of the ~60 Win10/11
   APIs that wxrsys.dll re-implements and exports under the same name (OpenProcess,
   CoCreateInstance, GetSystemDirectoryW, the appmodel package APIs, ...).  The layer's own
   definitions must win over the SDK's, because the layer's export table is what the loader
   binds the target UWP app's imports to (src\layer\wxrldr.inc, g_wxr_forced[]).  Only the layer
   defines this macro: dcomp.dll and wxrstub.dll also include the neutralisation header, but
   they want the REAL Win7 functions, not the layer's. */
#define WXR_SDKNEUTRAL_SHADOWED
#include "wxr_sdkneutral_begin.h"
#include <windows.h>
#include <commctrl.h>
#include <tlhelp32.h>
#include <stdlib.h>
#include <objbase.h>
#include <apiquery2.h>
#include <appmodel.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <wchar.h>
#include "wxr_sdkneutral_end.h"
#include "wxr_compat.h"
#include "wxr_hstring.h"
#include "wxrlog.h"

typedef LONG NTSTATUS;
#define STATUS_SUCCESS            ((NTSTATUS)0)
#define STATUS_NOT_IMPLEMENTED    ((NTSTATUS)0xC0000002)
#undef STATUS_INVALID_HANDLE
#define STATUS_INVALID_HANDLE ((NTSTATUS)0xC0000008)
#undef STATUS_INVALID_PARAMETER
#define STATUS_INVALID_PARAMETER ((NTSTATUS)0xC000000D)
#define STATUS_CANCELLED          ((NTSTATUS)0xC0000120)
#define STATUS_NOT_FOUND          ((NTSTATUS)0xC0000225)
#define STATUS_BUFFER_TOO_SMALL   ((NTSTATUS)0xC0000023)
#undef STATUS_NO_MEMORY
#define STATUS_NO_MEMORY ((NTSTATUS)0xC0000017)
#define ERROR_NO_PACKAGE_ID       15700

/* ---------------- logging ----------------
   The log engine lives in wxrlog.c and implements the "failure only" policy:
   every line goes into a bounded in-memory ring, and the disk is touched only
   when the app fails (Retail) or on every line (Debug/Release).
   See wxrlog.h for the contract and trash\FASE4-DIAGNOSTICO.md for the design. */
static CRITICAL_SECTION g_cs; static int g_cs_init;
/* keeps the caller's last error: opening the log file sets ERROR_ALREADY_EXISTS, which turned CreateStateSubcontainer's "not found"
   into "already exists" (Clock's ApplicationData containers could not be created) */
static void slog(const char *fmt, ...) {
  static LONG n; char b[512]; va_list ap; DWORD le;
  le = GetLastError();
  if (InterlockedIncrement(&n) > 40000) return;
  va_start(ap, fmt); _vsnprintf(b, sizeof b - 1, fmt, ap); va_end(ap); b[sizeof b - 1] = 0;
  if (!strncmp(b, "[shell]", 7) || !strncmp(b, "[win]", 5) || !strncmp(b, "[rgaf]", 6)) { char d[560]; _snprintf(d, sizeof d - 2, "%s\n", b); OutputDebugStringA(d); }   /* shows up inline in wxrrun's log */
  wxr_log_line(NULL, b);
  SetLastError(le);
}
__declspec(dllexport) void WINAPI WxrLog(const char *s) { if (s) slog("%s", s); }   /* wxrstub's rt_log writes here too */
#define STUB_LOG(n) slog("[stub] %s called", n)

/* ---- failure reporting (mandato: "logs que muestren cuando una app falla y el por que") ----
   The layer runs inside the app; the broker (wxrsvc) owns the app's lifetime and is the only
   place that knows *which* app died.  The broker calls WxrLogFailure via the exported symbol
   when the app goes down, and the layer writes the record to <root>\Logs\failures.log and
   flushes the in-memory ring so the lines that led to the death are on disk as well.
   The layer also calls it itself when it detects an unrecoverable failure. */
__declspec(dllexport) void WINAPI WxrLogFailure(const char *app, const char *aumid, const char *exe,
                                                const char *phase, const char *hr, const char *detail) {
  wxr_log_failure(app, aumid, exe, phase, hr, detail);
}

/* Called by the loader's logging thunks for imports nobody implements (r11 = name). Returns 0.
   The assembler entry point WxrUnimpl lives in wxrsys_asm.asm and calls this function, so it must have
   C linkage for the MASM `call WxrUnimplC` to resolve to the same symbol. */
__declspec(dllexport) ULONG_PTR WxrUnimplC(const char *name) {
  slog("[unimpl] %s called (generated thunk)", name ? name : "?");
  if (name && (!strncmp(name, "Nt", 2) || !strncmp(name, "Zw", 2) || !strncmp(name, "Rtl", 3))) return (ULONG_PTR)STATUS_NOT_IMPLEMENTED;
  return 0;
}
/* The asm entry (WxrUnimpl) is in wxrsys_asm.asm: MASM cannot be used inline in C, and the MASM
   build of the thunk table is byte-identical to the original GNU assembler output.
   The thunk did  lea r11,[name] ; jmp [IAT]  so r11 = name.  Keep rcx,rdx,r8,r9. */

static void obj_type_name(HANDLE h, char *out, size_t n);

/* Forward declarations for the three Win32 APIs the layer replaces.  MSVC's kernel32.lib has strong
   definitions of CreateFileW / GetModuleHandleW / LoadLibraryExW, so the implementations are named
   Wxr* here and re-exported under their original names through wxrsys.def forwarders (the same
   mechanism the layer already uses for CreateWindowExW = WxrCreateWindowExW).  MinGW's import libs
   are weak, which is why the original build could define them under their own names directly. */
__declspec(dllexport) HANDLE WINAPI WxrCreateFileW(LPCWSTR n, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE tmpl);
__declspec(dllexport) HMODULE WINAPI WxrGetModuleHandleW(LPCWSTR n);
__declspec(dllexport) HMODULE WINAPI WxrLoadLibraryExW(LPCWSTR n, HANDLE file, DWORD fl);

/* ---- forward declarations for the APIs the layer re-implements (FASE 5 / 5.2.3) ----
   The layer deliberately re-implements a set of Win10/11 APIs that Win7 lacks or behaves differently
   (OpenProcess with PROCESS_QUERY_LIMITED_INFORMATION semantics, the COM interposition points, the
   appmodel package APIs, ...).  The SDK declares those names with __declspec(dllimport); the layer's
   own definitions carry __declspec(dllexport), which used to produce 62 C4273 + 8 C4024-style
   "inconsistent DLL linkage" warnings.

   The SDK declarations are neutralised in wxr_sdkneutral_begin.h / wxr_sdkneutral_end.h (the same
   mechanism the project already used for DllCanUnloadNow & friends), so the layer's definitions are
   now the only ones and the warnings are gone.

   These three need one extra step: they are *called* by an .inc that is included BEFORE the .inc
   that defines them (wxrdx.inc -> wxrcompat.inc, wxrapisets.inc -> wxrcompat.inc,
   wxrwin8.inc -> wxrscm.inc).  Without a prototype MSVC would assume "int (...)" (C4013) and then
   reject the real definition (C2375).  The declarations below carry __declspec(dllexport) so that
   they match the definitions exactly - the same pattern the layer already uses for
   GetCurrentPackageFamilyName (see wxrapisets.inc). */
__declspec(dllexport) UINT WINAPI GetSystemDirectoryW(LPWSTR buf, UINT cch);
__declspec(dllexport) HRESULT WINAPI CoWaitForMultipleHandles(DWORD flags, DWORD timeout, ULONG n, LPHANDLE h, LPDWORD idx);
__declspec(dllexport) VOID WINAPI RaiseFailFastException(PEXCEPTION_RECORD r, PCONTEXT c, DWORD flags);

#include "wxrntdll.inc"
#include "wxrdevquery.inc"
#include "wxrapisets.inc"
#include "wxruser.inc"
#include "wxrcom.inc"
#include "wxrgdk.inc"
#include "wxrmarshal.inc"
#include "wxrwin8.inc"
#include "wxractivation.inc"
#include "wxrdx.inc"   /* D3D 11.2/11.3 tear-offs over Win7's D3D 11.1 (Win10 d2d1) */
#ifndef ERROR_BAD_COMPRESSION_BUFFER
#define ERROR_BAD_COMPRESSION_BUFFER 605L
#endif
#include "wxrcab.inc"  /* Compression API (cabinet.dll #40/#43/#45), MSZIP: Win10 d2d1's compressed built-in effect shaders */
#include "wxrshellapi.inc"
#include "wxrstream.inc"
#include "wxruri.inc"
#include "wxrerror.inc"
#include "wxrinet.inc"
#include "wxrcompat.inc"
#include "wxraudio.inc"
#include "wxrmisc.inc"
#include "wxrclasses.inc"
#include "wxrbuiltin.inc"
#include "wxrscm.inc"
#include "wxrpackage.inc"
/* the crash trap: explains an unhandled exception instead of dying silently (FASE 4).
   It sits here because it needs g_aumid (wxrpackage.inc) and must be callable from
   wxr_start (wxrldr.inc, below). */
#include "wxrtrap.inc"
#include "wxrldr.inc"       /* the loader layer: runs the image's Win10 files */
#include "wxrstorage.inc"   /* StorageFolder stand-in for Package.InstalledLocation */
#include "wxrprop.inc"      /* MF property handler for tags, propsys lookup, no third-party in-proc COM */
#include "wxrgameinput.inc"   /* GameInput stand-in when the real one (its Win10 service) fails */
#include "wxrgetproc.inc"
#include "wxrwait.inc"
/* mrt100.dll (Windows' own .NET Native runtime stub, delay-loaded by mrt100_app.dll; Win7 has none): mrt100_app asks for an optional
   "managed runtime service" inside a __try that only swallows exception 0x505 and then uses its built-in defaults. */
/* user32 private #2633/#2647/#2648 (ordmap names): InputHost's ActivationController for each CoreWindow (19041.3803 InputHost:
   BOOL CreateActivationObject(kind, in, HANDLE *out), FALSE -> WIL fail-fast in Windows.UI's WndProc). Win7 has no activation objects:
   each one is an unsignalled event, configure/destroy succeed (the event is left open). */
__declspec(dllexport) BOOL WINAPI NtUserCreateActivationObject(int kind, void *in, HANDLE *out) { (void)in; if (out) *out = CreateEventW(NULL, TRUE, FALSE, NULL); slog("[stub] NtUserCreateActivationObject(kind %d) -> event %p", kind, out ? *out : NULL); return TRUE; }
__declspec(dllexport) BOOL WINAPI NtUserConfigureActivationObject(void *a, void *b, void *c, void *d) { (void)a; (void)b; (void)c; (void)d; return TRUE; }
__declspec(dllexport) BOOL WINAPI NtUserDestroyActivationObject(void *h) { (void)h; return TRUE; }
__declspec(dllexport) void *WINAPI GetManagedRuntimeService(const GUID *id, void *arg) { (void)id; (void)arg; RaiseException(0x505, 0, 0, NULL); return NULL; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { (void)x; if (r == DLL_PROCESS_ATTACH) { g_self = h; wxr_start(h); } return TRUE; }

















#include "wxrpump.inc"
#include "wxrshell.inc"
