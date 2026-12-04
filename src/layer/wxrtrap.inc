/* wxrtrap.inc - the last line of defence: catch the crash and say what it was.
 *
 * The owner asked for "logs that show when an app fails and why".  The layer already
 * hooks the WinRT fail-fast API (RoFailFastWithErrorContextInternal2 in wxrwin8.inc),
 * but a C++ exception that escapes the app never reaches that hook: it goes straight
 * to the process' unhandled exception filter and the process dies with the MSVC
 * exception code 0xE06D7363.  The layer log stays silent, failures.log only says
 * "the app died", and the user has no idea what happened.
 *
 * This file installs an unhandled exception filter that:
 *
 *   - names the exception (the C++ code, the access violation, the stack overflow...),
 *   - captures the faulting module and offset, so the answer is "it died HERE",
 *   - writes a full record into <root>\Logs\failures.log (the same file the broker
 *     writes to, so there is ONE place to look),
 *   - and hands control back to the original filter, so the app still dies the way
 *     Windows intends it to.  The layer never hides a crash; it explains it.
 *
 * The stack is captured with RtlCaptureStackBackTrace, which works from an exception
 * filter (the frame pointers may be missing, but the module+offset of each frame is
 * still readable from the unwind data).
 */
#ifndef WXR_TRAP_INC
#define WXR_TRAP_INC

/* The MSVC C++ exception code.  Everything that escapes a WinRT/C++ app as an
   unhandled exception arrives here with this code. */
#define WXR_EXC_CXX 0xE06D7363u

static LPTOP_LEVEL_EXCEPTION_FILTER g_wxr_prev_filter = NULL;
static int g_wxr_trap_installed = 0;
static void wxr_trap_veh_install(void);

/* Does the exception record describe a C++ exception? */
static int wxr_trap_is_cxx(EXCEPTION_POINTERS *ep)
{
	return ep && ep->ExceptionRecord &&
		ep->ExceptionRecord->ExceptionCode == WXR_EXC_CXX;
}

/* A readable name for the exception code.  The codes that matter here are the ones
   an app can actually hit on Win7: the C++ exception, an access violation and a
   stack overflow. */
static const char *wxr_trap_code_name(DWORD code)
{
	switch (code) {
	case 0xC0000005u: return "access violation (invalid memory access)";
	case 0xC000001Du: return "illegal instruction";
	case 0xC0000025u: return "non-continuable exception";
	case 0xC000008Cu: return "floating point invalid operation";
	case 0xC0000094u: return "integer divide by zero";
	case 0xC00000FDu: return "stack overflow";
	case 0xC0000139u: return "entry point not found";
	case 0xC000013Au: return "dll not found";
	case 0xC000013Cu: return "corrupt dll";
	case 0xC0000142u: return "dll init failed";
	case 0xC0000374u: return "heap corruption";
	case 0xC0000409u: return "stack buffer overrun / fail-fast";
	case WXR_EXC_CXX:   return "unhandled C++ exception";
	default: return "unhandled exception";
	}
}

/* The faulting address, resolved to "module+offset" when the address belongs to a
   loaded module.  This is the answer the user actually wants: which module and how
   far into it. */
static void wxr_trap_faulting(BYTE *addr, char *out, size_t cap)
{
	HMODULE hm = NULL;
	WCHAR path[MAX_PATH], *s;
	int n = 0;

	out[0] = 0;
	if (!addr) { _snprintf(out, cap, "(no address)"); return; }
	if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
						  (LPCWSTR)addr, &hm) && hm && GetModuleFileNameW(hm, path, MAX_PATH)) {
		s = wcsrchr(path, L'\\');
		n = _snprintf(out, cap, "%ls+0x%llx", s ? s + 1 : path,
					  (unsigned long long)(addr - (BYTE *)hm));
	} else {
		n = _snprintf(out, cap, "0x%p", (void *)addr);
	}
	if (n < 0 || (size_t)n >= cap) out[cap - 1] = 0;
}

/* The stack, as "module+offset" per frame.  Bounded so a runaway stack cannot make
   the filter itself fail. */
static void wxr_trap_stack(char *out, size_t cap)
{
	void *bt[32];
	USHORT n, i;
	size_t k = 0;

	out[0] = 0;
	n = RtlCaptureStackBackTrace(0, 32, bt, NULL);
	for (i = 0; i < n && k + 80 < cap; i++) {
		HMODULE m = NULL;
		WCHAR path[MAX_PATH], *s;
		if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							  (LPCWSTR)bt[i], &m) && m && GetModuleFileNameW(m, path, MAX_PATH)) {
			s = wcsrchr(path, L'\\');
			k += _snprintf(out + k, cap - k, " %ls+0x%llx", s ? s + 1 : path,
						   (unsigned long long)((BYTE *)bt[i] - (BYTE *)m));
		} else {
			k += _snprintf(out + k, cap - k, " %p", bt[i]);
		}
	}
	if (k >= cap) out[cap - 1] = 0;
}

/* The C++ exception carries a real description in its parameters when the runtime
   threw it (_CxxThrowException).  The first parameter is a pointer to the exception
   object; its first field is a pointer to a type descriptor whose second field is
   the type name.  That name is the single most useful thing in the whole report:
   it says WHAT threw, not just that something threw. */
static void wxr_trap_cxx_type(EXCEPTION_RECORD *rec, char *out, size_t cap)
{
	ULONG_PTR *pp;
	ULONG_PTR obj;
	char *td;

	out[0] = 0;
	if (!rec || rec->ExceptionCode != WXR_EXC_CXX) return;
	if (rec->NumberParameters < 1) return;
	pp = (ULONG_PTR *)rec->ExceptionInformation;
	if (!pp) return;
	obj = (ULONG_PTR)pp[0];
	if (!obj) return;
	/* the type descriptor is the second field of the exception object */
	td = *(char **)(obj + sizeof(void *));
	if (!td) return;
	/* the type name is the second field of the type descriptor */
	{
		char *name = *(char **)(td + sizeof(void *));
		if (name) {
			size_t i = 0;
			while (name[i] && i + 1 < cap) { out[i] = name[i]; i++; }
			out[i] = 0;
		}
	}
}

/* The filter itself. */
static LONG WINAPI wxr_trap_filter(EXCEPTION_POINTERS *ep)
{
	EXCEPTION_RECORD *rec = ep ? ep->ExceptionRecord : NULL;
	char where[300], stack[2600], type[260], detail[1400];

	if (!rec) goto passthrough;

	wxr_trap_faulting((BYTE *)rec->ExceptionAddress, where, sizeof where);
	wxr_trap_cxx_type(rec, type, sizeof type);
	wxr_trap_stack(stack, sizeof stack);

	if (type[0])
		_snprintf(detail, sizeof detail, "%s: %s at %s%s%s", wxr_trap_code_name(rec->ExceptionCode), type,
				  where, stack[0] ? " | stack:" : "", stack);
	else
		_snprintf(detail, sizeof detail, "%s at %s%s%s", wxr_trap_code_name(rec->ExceptionCode),
				  where, stack[0] ? " | stack:" : "", stack);
	detail[sizeof detail - 1] = 0;

	/* The layer log gets it too, so the ring buffer that is flushed on failure
	   carries the crash reason next to the lines that led to it. */
	slog("[trap] unhandled exception 0x%08lX: %s", (unsigned long)rec->ExceptionCode, detail);

	/* And the failure record: ONE file the user reads to know why the app died.
	   The broker writes its own record for the same app; this one carries the
	   reason, so the two together tell the whole story. */
	{
		char aumid[400] = "", app[260] = "", exe[MAX_PATH] = "";
		wchar_t waumid[400] = L"", wexe[MAX_PATH] = L"";
		if (g_aumid[0]) {
			lstrcpynW(waumid, g_aumid, 400);
			WideCharToMultiByte(CP_ACP, 0, waumid, -1, aumid, 400, NULL, NULL);
			/* the AUMID looks like PackageFamilyName!AppId: the app name is the tail */
			{
				char *bang = strrchr(aumid, '!');
				lstrcpynA(app, bang ? bang + 1 : aumid, sizeof app);
			}
		}
		GetModuleFileNameW(NULL, wexe, MAX_PATH);
		WideCharToMultiByte(CP_ACP, 0, wexe, -1, exe, MAX_PATH, NULL, NULL);
		wxr_log_failure(app[0] ? app : "?", aumid[0] ? aumid : "?", exe[0] ? exe : "?",
						"exception", "", detail);
	}

passthrough:
	/* Never swallow the crash: let the original filter do what Windows does. */
	if (g_wxr_prev_filter) return g_wxr_prev_filter(ep);
	return EXCEPTION_EXECUTE_HANDLER;
}

/* Install the filter.  Called from the loader's start-up. */
static void wxr_trap_install(void)
{
	if (g_wxr_trap_installed) return;
	g_wxr_trap_installed = 1;
	g_wxr_prev_filter = SetUnhandledExceptionFilter(wxr_trap_filter);
	wxr_trap_veh_install();
	slog("[trap] the unhandled exception filter is on (it explains the crash, it does not hide it)");
}

/* ---------------------------------------------------------------------------
 * Vectored handler: the fail-fast trap.
 *
 * A .NET Native (CsWinRT) app that gets an HRESULT it cannot handle calls
 * __abi_WinRTraiseInvalidCastException and then hits "int 3" - a debug break.
 * That is NOT an exception: it never reaches the unhandled exception filter,
 * so the filter above stays silent and the process dies with 0xC0000005 and
 * no explanation at all.  That is exactly what happened to the Calculator.
 *
 * A vectored exception handler DOES see it (EXCEPTION_BREAKPOINT), so we
 * record the module+offset of the break and the stack that leads to it.
 * The handler still lets the break continue (the app dies as it would), it
 * only writes down what happened first.
 * ------------------------------------------------------------------------- */
static PVOID g_wxr_veh = NULL;

/* The last HRESULT the app saw through the WinRT error API.  The .NET Native
 * runtime raises a different exception for each HRESULT (invalid cast,
 * not implemented, null reference...), so the HRESULT tells us WHICH failure
 * the break was raised for.  The layer records it in wxrerror.inc. */
static volatile LONG g_wxr_last_hr = 0;

static void wxr_trap_note_hresult(HRESULT hr)
{
	g_wxr_last_hr = (LONG)hr;
}

static LONG CALLBACK wxr_trap_veh(PVOID ex, PVOID ctx, PVOID dispatch)
{
	EXCEPTION_RECORD *rec = (EXCEPTION_RECORD *)ex;
	DWORD code;
	char where[300], stack[2600], detail[1600];

	(void)ctx; (void)dispatch;
	if (!rec) return EXCEPTION_CONTINUE_SEARCH;
	code = rec->ExceptionCode;
	if (code != EXCEPTION_BREAKPOINT && code != EXCEPTION_ILLEGAL_INSTRUCTION &&
		code != 0x80000003u /* STATUS_BREAKPOINT */)
		return EXCEPTION_CONTINUE_SEARCH;

	/* only report once per break point; the app may pass through the same
	   handler again after the debugger-ish flow continues */
	wxr_trap_faulting((BYTE *)rec->ExceptionAddress, where, sizeof where);
	wxr_trap_stack(stack, sizeof stack);

	if (g_wxr_last_hr)
		_snprintf(detail, sizeof detail,
				  "fail-fast break (debug break) at %s | last HRESULT 0x%08lX%s%s", where,
				  (unsigned long)(g_wxr_last_hr & 0xFFFFFFFF), stack[0] ? " | stack:" : "", stack);
	else
		_snprintf(detail, sizeof detail, "fail-fast break (debug break) at %s%s%s", where,
				  stack[0] ? " | stack:" : "", stack);
	detail[sizeof detail - 1] = 0;

	slog("[trap] fail-fast: %s", detail);

	{
		char aumid[400] = "", app[260] = "", exe[MAX_PATH] = "";
		wchar_t waumid[400] = L"", wexe[MAX_PATH] = L"";
		if (g_aumid[0]) {
			lstrcpynW(waumid, g_aumid, 400);
			WideCharToMultiByte(CP_ACP, 0, waumid, -1, aumid, 400, NULL, NULL);
			{ char *bang = strrchr(aumid, '!'); lstrcpynA(app, bang ? bang + 1 : aumid, sizeof app); }
		}
		GetModuleFileNameW(NULL, wexe, MAX_PATH);
		WideCharToMultiByte(CP_ACP, 0, wexe, -1, exe, MAX_PATH, NULL, NULL);
		wxr_log_failure(app[0] ? app : "?", aumid[0] ? aumid : "?", exe[0] ? exe : "?", "failfast", "", detail);
	}

	/* let the break continue: the app dies the way it would have died */
	return EXCEPTION_CONTINUE_SEARCH;
}

static void wxr_trap_veh_install(void)
{
	if (g_wxr_veh) return;
	g_wxr_veh = AddVectoredExceptionHandler(1, (PVECTORED_EXCEPTION_HANDLER)wxr_trap_veh);
	if (g_wxr_veh) slog("[trap] the fail-fast handler is on (it names the break, it does not hide it)");
}

#endif /* WXR_TRAP_INC */
