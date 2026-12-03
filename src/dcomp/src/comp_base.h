#pragma once
/* comp_base.h - types shared by the generated plumbing (comp_gen.c) and the hand-written implementation */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
/* dcomp.dll provides its own DllCanUnloadNow / DllGetClassObject (COM server entry points).  The SDK
   declares them too, and MSVC refuses a __declspec(dllexport) definition next to an existing
   declaration ("error C2375: redefinition; different linkage"), so the SDK's declaration is renamed
   out of the way.  See wxr_sdkneutral_begin.h for the full rationale. */
#include "wxr_sdkneutral_begin.h"
#include <windows.h>
#include <winstring.h>
#include <stdio.h>
#include "wxr_sdkneutral_end.h"
typedef struct CObj CObj;
typedef struct CView { const void *vt; CObj *obj; } CView;          /* every COM interface pointer we hand out points at one of these */
typedef struct IfaceEntry { const GUID *iid; const void *vt; const char *name; } IfaceEntry;
typedef struct ClassDesc {
    const WCHAR *name; const char *sname; int base; const IfaceEntry *ifs; const IfaceEntry *statics;
    const char *def_iface; int activatable;
} ClassDesc;
HRESULT comp_unimpl(const char *what);
void comp_log(const char *fmt, ...);
HRESULT STDMETHODCALLTYPE cv_QI(void *This, REFIID r, void **p);
ULONG STDMETHODCALLTYPE cv_AddRef(void *This);
ULONG STDMETHODCALLTYPE cv_Release(void *This);
HRESULT STDMETHODCALLTYPE cv_GetIids(void *This, ULONG *c, IID **i);
HRESULT STDMETHODCALLTYPE cv_GetRuntimeClassName(void *This, HSTRING *n);
HRESULT STDMETHODCALLTYPE cv_GetTrustLevel(void *This, TrustLevel *t);
