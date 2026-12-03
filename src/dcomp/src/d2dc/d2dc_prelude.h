/* d2dc_prelude.h - forced include (cl /FI) for the dcomp project.
 *
 * WHY THIS EXISTS:
 *   dcomp.dll is written in plain C and calls Direct2D through the C interface layout
 *   (vtable structs + the ID2D1*_Method() accessor macros).  The Windows SDK that ships with
 *   Visual Studio declares the Direct2D interfaces as C++ CLASSES only ("interface
 *   DX_DECLARE_INTERFACE(...) ID2D1RenderTarget : public ID2D1Resource { ... }"), so in C mode
 *   the SDK's <d2d1.h> only gives forward declarations: there is no lpVtbl member and no
 *   ID2D1*_Method() accessor.  Every D2D call in dcomp would fail with
 *       error C2037: 'ID2D1RenderTarget' struct/union undefined
 *
 *   MinGW-w64's <d2d1.h> does provide those C definitions, and the original MinGW build of
 *   dcomp.dll used exactly them.  That header is Public Domain ("This file has no copyright
 *   assigned and is placed in the Public Domain", mingw-w64 runtime package), so it is vendored
 *   verbatim into src/dcomp/src/d2dc/ and used here.  This keeps the Direct2D call sequence and
 *   the vtable layout bit-for-bit identical to the original build.
 *
 * WHAT THIS FILE DOES:
 *   MinGW's header uses two MinGW-only macros:
 *     - __CRT_UUID_DECL(...)  : a __uuidof emulation that is an EMPTY macro in C mode.
 *                               Here it is defined as empty, exactly like MinGW does.
 *     - DEFINE_GUID(name, ...) : MinGW's guiddef.h.  The SDK's <guiddef.h> has the same macro
 *                               (extern const GUID name; unless INITGUID is defined), and it
 *                               declares the GUID only - the definitions live in the SDK's
 *                               uuid.lib, which dcomp does not link because it never uses the
 *                               IID_ID2D1* symbols (it defines its own local copies).
 *
 *   The SDK's own <d2d1.h> must NOT be pulled in as well: it would redefine D2D1_COLOR_F and
 *   friends.  The vendored copy lives in src/dcomp/src/d2dc, which is the FIRST entry of the
 *   dcomp project's AdditionalIncludeDirectories, so "#include <d2d1.h>" resolves to it.
 *   The two headers use different include guards (_D2D1_H vs _D2D1_H_), so a stray SDK include
 *   would not be suppressed - hence the check below, which turns the SDK's header into an error
 *   with a readable message instead of a wall of duplicate typedefs.
 */
#ifndef WXR_D2DC_PRELUDE_H
#define WXR_D2DC_PRELUDE_H

/* MinGW's __uuidof emulation: an empty macro in C mode (see mingw-w64 _mingw.h). */
#ifndef __CRT_UUID_DECL
#define __CRT_UUID_DECL(type, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8)
#endif

/* MinGW spells the Direct2D helper functions' return type WINBOOL; the SDK/Windows headers call
   the same type BOOL.  Only D2D1InvertMatrix() and D2D1IsMatrixInvertible() use it. */
#ifndef WINBOOL
#define WINBOOL BOOL
#endif

/* The SDK's <d2d1.h> must not be used together with the vendored C definitions.  If something
   still pulls it in, say so clearly instead of failing with hundreds of duplicate typedefs. */
#ifdef _D2D1_H_
#error "The SDK's <d2d1.h> was included next to the vendored Direct2D C headers in src/dcomp/src/d2dc. Only one of them may be used."
#endif

#endif /* WXR_D2DC_PRELUDE_H */
