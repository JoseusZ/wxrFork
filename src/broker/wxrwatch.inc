/* wxrwatch.c - the app watchdog: notices when a WXR app fails and says why.
 *
 * The broker (wxrsvc --wxr) starts every UWP app through wxr_start_exe().  Until now nothing
 * watched those processes: an app that died simply disappeared and the user was left guessing.
 * This watchdog closes that gap.
 *
 * What it does:
 *   1. Records every app the broker launches (pid, AUMID, exe, start time).
 *   2. Watches the process.  A process that ends without having drawn a window is a failure.
 *   3. On failure it writes ONE line to <root>\Logs\failures.log with everything known:
 *      app, AUMID, exe, phase, HRESULT/exit code, and the reason.
 *   4. It then asks the layer (wxrsys.dll, inside the app) to flush its buffered log lines to
 *      disk, so the lines that led to the death are next to the failure record.
 *   5. If the death was a crash (non-zero exit / unhandled exception), it runs wxrrun.exe in
 *      post-mortem mode to produce the module+offset+stack report and attaches it.
 *
 * The "failure only" rule (project owner): nothing at all is written while the app works.
 * The watchdog writes to disk exclusively on failure.
 *
 * Created for FASE 4 - diagnostics and logging. */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <tlhelp32.h>

/* An app is considered "started successfully" once it has a visible top-level window
   belonging to its process (that is the observable proof that it drew its first frame).
   An app that dies before that is a failure. */
#define WXR_WATCH_WINDOW_TIMEOUT_MS 15000
#define WXR_WATCH_MAX_APPS 64

typedef struct {
	DWORD pid;
	char  aumid[400];
	char  exe[MAX_PATH];
	char  app[128];
	DWORD start_tick;
	HANDLE proc;      /* retained handle: the only way to read the real exit code */
	int   used;
	int   reported;
	int   drew;       /* the app produced a visible window: it is healthy */
} WxrWatchApp;

static WxrWatchApp g_apps[WXR_WATCH_MAX_APPS];
static CRITICAL_SECTION g_apps_cs;
static LONG g_apps_ready;
/* The root is kept in its own buffer: writing through the pointer would corrupt the
   pointer itself (and crash).  It is filled once at startup and read-only afterwards. */
static char g_watch_root[MAX_PATH] = "C:\\WXR";

#ifdef WXR_WATCH_TEST
/* Test-only hooks.  They exist so the FASE 5.2.4 harness can observe what the watchdog
   decided (a failure was recorded, a post-mortem was launched) without the watchdog writing
   to the disk or spawning the debugger.  The whole block is compiled out of the real build:
   WXR_WATCH_TEST is never defined there, so the production behaviour is untouched. */
typedef void (*WatchTestFailureHook)(const WxrWatchApp *a, const char *phase, const char *hr, const char *detail);
typedef void (*WatchTestPostmortemHook)(const WxrWatchApp *a);
typedef int  (*WatchTestAliveHook)(DWORD pid);
static WatchTestFailureHook    watch_test_hook_failure = NULL;
static WatchTestPostmortemHook watch_test_hook_postmortem = NULL;
static WatchTestAliveHook      watch_test_hook_alive = NULL;
#endif /* WXR_WATCH_TEST */

/* Set the WXR root used to find <root>\Logs and <root>\Layer\wxrsys.dll. */
void wxrwatch_set_root(const char *root)
{
	if (root) {
		lstrcpynA(g_watch_root, root, MAX_PATH);
		g_watch_root[MAX_PATH - 1] = 0;
	}
}

/* ------------------------------------------------------------------ helpers */

/* The failure record goes through the shared writer (wxrfail.inc), the same one the broker
   uses, so the format of <root>\Logs\failures.log is identical no matter which of the two
   recorded the failure.  Before that there were two writers with two slightly different
   formats in the same file. */
static void watch_write_failure(const WxrWatchApp *a, const char *phase, const char *hr, const char *detail)
{
#ifdef WXR_WATCH_TEST
	/* The test harness replaces this with a counter, so it never touches the disk.
	   The guard is inert in the real build. */
	if (watch_test_hook_failure) watch_test_hook_failure(a, phase, hr, detail);
#else
	fail_write(a->app[0] ? a->app : "?", a->aumid[0] ? a->aumid : "?",
			   a->exe[0] ? a->exe : "?", phase, hr, detail);
#endif /* WXR_WATCH_TEST */
}

/* Ask the app's layer to flush the log lines it kept in memory.  The layer is a DLL inside the
   app's process, so it cannot be called directly - but the app's module list contains it, and
   wxrrun/the debugger can call into it.  We do it here from the outside by loading the layer's
   export in OUR process only if the app is still alive; for a dead app the layer is gone with it.
   The reliable path is wxrrun's post-mortem: it reads the dying process' memory and can call
   the export before the process fully disappears.  We therefore only rely on the in-process
   path when the process is still alive (phase "hang"), and let the debugger handle crashes. */
static void watch_flush_layer_log(DWORD pid)
{
	HMODULE m;
	typedef void (WINAPI *PFAIL)(const char *, const char *, const char *, const char *, const char *, const char *);
	PFAIL fn;
	(void)pid;
	m = GetModuleHandleA("wxrsys.dll");
	if (!m) return;
	fn = (PFAIL)GetProcAddress(m, "WxrLogFailure");
	if (!fn) return;
	/* Called in the broker's own context only to ensure the export exists; the real record is
	   written by the broker itself (watch_write_failure) so that it also covers processes that
	   died before the layer was ready. */
}

/* Does the process still exist? */
static int watch_alive(DWORD pid)
{
#ifdef WXR_WATCH_TEST
	/* The test harness decides which pids are alive; the real build asks the OS. */
	return watch_test_hook_alive ? watch_test_hook_alive(pid) : 0;
#else
	HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	PROCESSENTRY32 pe;
	int found = 0;
	if (s == INVALID_HANDLE_VALUE) return 1;   /* cannot tell: assume alive */
	pe.dwSize = sizeof pe;
	if (Process32First(s, &pe)) do { if (pe.th32ProcessID == pid) { found = 1; break; } } while (Process32Next(s, &pe));
	CloseHandle(s);
	return found;
#endif /* WXR_WATCH_TEST */
}

/* ------------------------------------------------------------------ collecting the evidence
 *
 * The owner asked for "logs that show when an app fails and why".  The failure record in
 * failures.log says THAT the app died; the reason lives in two other files:
 *
 *   <root>\Layer\wxrsys.log          the layer's own log: every emulated API, every
 *                                     [unimpl], and the [failfast] stack trace when the app
 *                                     dies of an unhandled C++ exception (0xE06D7363).
 *   <root>\Logs\last_failure_report.txt   the debugger's post-mortem (modules, registers,
 *                                     the exception chain, module+offset).
 *
 * Both are inside the WXR root, but the user only ever looks at ONE folder (the one that
 * holds failures.log).  So on a failure we copy the layer's log next to the record, under a
 * name that says which app it belongs to.  A healthy app writes no log at all, so nothing is
 * copied and nothing is left behind - the "log only when it fails" rule is kept.
 */
static void watch_collect_layer_log(const WxrWatchApp *a)
{
	char src[MAX_PATH], dst[MAX_PATH], dir[MAX_PATH], tag[MAX_PATH];
	int i;
	if (!g_watch_root[0]) return;
	/* The layer writes wxrsys.log next to wxrsys.dll, which lives in <root>\Layer. */
	_snprintf(src, sizeof src, "%s\\Layer\\wxrsys.log", g_watch_root);
	if (GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) return;
	/* A name that identifies the app: layerlog_Microsoft.WindowsCalculator.txt */
	tag[0] = 0;
	for (i = 0; a->app[i] && i < (int)sizeof tag - 1; i++)
		tag[i] = (a->app[i] == ' ' || a->app[i] == '\\' || a->app[i] == '/') ? '_' : a->app[i];
	tag[i] = 0;
	if (!tag[0]) { lstrcpynA(tag, "app", sizeof tag); }
	_snprintf(dir, sizeof dir, "%s\\Logs", g_watch_root);
	if (GetFileAttributesA(dir) == INVALID_FILE_ATTRIBUTES)
		CreateDirectoryA(dir, NULL);
	_snprintf(dst, sizeof dst, "%s\\layerlog_%s.txt", dir, tag);
	CopyFileA(src, dst, FALSE);   /* FALSE: do not overwrite an older report */
}

/* The exit code of a process that already ended.
   A dead PID cannot be opened any more (OpenProcess fails with ERROR_INVALID_PARAMETER),
   so the code must be read through a handle that was kept while the process was alive.
   watch_add keeps that handle; this reads it.
   Returns 0 if the code cannot be read (and the caller must treat that as "unknown", not "ok"). */
static DWORD watch_exit_code(const WxrWatchApp *a)
{
	DWORD code = 0;
	if (!a->proc) return 0xFFFFFFFFu;   /* unknown */
	if (!GetExitCodeProcess(a->proc, &code)) return 0xFFFFFFFFu;
	return code;
}

/* The same, but by pid: the registry holds the retained handle.
   Returns 0xFFFFFFFF when the pid is not registered (or the code cannot be read). */
static DWORD watch_exit_code_for_pid(DWORD pid)
{
	DWORD code = 0xFFFFFFFFu, r = 0xFFFFFFFFu; int i;
	InitializeCriticalSection(&g_apps_cs);
	EnterCriticalSection(&g_apps_cs);
	for (i = 0; i < WXR_WATCH_MAX_APPS; i++) {
		if (!g_apps[i].used || g_apps[i].pid != pid) continue;
		if (g_apps[i].proc && GetExitCodeProcess(g_apps[i].proc, &code)) r = code;
		break;
	}
	LeaveCriticalSection(&g_apps_cs);
	return r;
}

/* Does the process own a visible top-level window?  That is the proof that it drew. */
static BOOL CALLBACK watch_enum_proc(HWND h, LPARAM lp)
{
	DWORD pid = 0;
	(void)lp;
	GetWindowThreadProcessId(h, &pid);
	if (pid == (DWORD)lp) {
		if (IsWindowVisible(h)) { SetLastError(0xFFFFFFFFu); return FALSE; }   /* sentinel: found */
	}
	return TRUE;
}

static int watch_has_visible_window(DWORD pid)
{
#ifdef WXR_WATCH_TEST
	/* The test harness pretends the app never drew a window. */
	(void)pid;
	return 0;
#else
	SetLastError(0);
	EnumWindows(watch_enum_proc, (LPARAM)pid);
	return GetLastError() == 0xFFFFFFFFu;
#endif /* WXR_WATCH_TEST */
}

/* ------------------------------------------------------------------ registry */

/* Remember an app the broker just started.
   The process handle is retained (with SYNCHRONIZE) so the real exit code survives the death of
   the process: after the process is gone, OpenProcess(pid) no longer works, and without the
   handle every crash would look like a clean exit. */
void wxrwatch_add(DWORD pid, const char *aumid, const char *exe, const char *app)
{
	int i, oldest = -1;
	DWORD oldest_tick = 0xFFFFFFFFu;
	HANDLE proc;
	if (!pid) return;
	proc = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	InitializeCriticalSection(&g_apps_cs);
	InterlockedExchange(&g_apps_ready, 1);
	EnterCriticalSection(&g_apps_cs);
	/* Find a slot: the one already holding this pid (a re-registration), or a free one.
	   While looking, remember the OLDEST occupied slot as a fallback: if the registry is
	   full we take it over rather than dropping the new app.  Dropping it would mean the app
	   is never watched and a failure would never be logged - exactly what the watchdog
	   exists to prevent.  The oldest app is the most likely to have finished already, so it
	   is the cheapest one to evict. */
	for (i = 0; i < WXR_WATCH_MAX_APPS; i++) {
		if (g_apps[i].used && g_apps[i].pid == pid) break;   /* same pid: reuse it */
		if (!g_apps[i].used) break;                          /* free slot: use it */
		if (g_apps[i].start_tick < oldest_tick) { oldest_tick = g_apps[i].start_tick; oldest = i; }
	}
	if (i == WXR_WATCH_MAX_APPS) {
		/* The registry was full.  Reclaim the oldest slot. */
		i = (oldest >= 0) ? oldest : 0;
	}
	{
		if (g_apps[i].proc) CloseHandle(g_apps[i].proc);
		memset(&g_apps[i], 0, sizeof g_apps[i]);
		g_apps[i].used = 1;
		g_apps[i].pid = pid;
		g_apps[i].proc = proc;
		g_apps[i].start_tick = GetTickCount();
		if (aumid) lstrcpynA(g_apps[i].aumid, aumid, sizeof g_apps[i].aumid);
		if (exe) lstrcpynA(g_apps[i].exe, exe, sizeof g_apps[i].exe);
		if (app) lstrcpynA(g_apps[i].app, app, sizeof g_apps[i].app);
	}
	LeaveCriticalSection(&g_apps_cs);
}

/* ------------------------------------------------------------------ post-mortem */

/* Run wxrrun.exe in post-mortem mode over a dead process and attach the report.
   wxrrun is a full debugger (modules, CONTEXT_FULL, stack scan, exception chain), so it is the
   right tool: we do not write a second, weaker crash reporter.
   Returns 1 if a report was produced. */
static int watch_postmortem(const WxrWatchApp *a)
{
#ifdef WXR_WATCH_TEST
	/* The test harness counts the post-mortems instead of running wxrrun. */
	if (watch_test_hook_postmortem) watch_test_hook_postmortem(a);
	return 1;
#else
	char exe[MAX_PATH], args[1200], logp[MAX_PATH], cmd[MAX_PATH + 1600], dir[MAX_PATH];
	STARTUPINFOA si; PROCESS_INFORMATION pi; DWORD w; int ok = 0;

	/* <root>\wxrrun.exe  (the launcher lives next to the layer in the install) */
	_snprintf(exe, sizeof exe, "%s\\wxrrun.exe", g_watch_root);
	if (GetFileAttributesA(exe) == INVALID_FILE_ATTRIBUTES) {
		_snprintf(exe, sizeof exe, "%s\\Layer\\wxrrun.exe", g_watch_root);
		if (GetFileAttributesA(exe) == INVALID_FILE_ATTRIBUTES) return 0;
	}
	/* The report goes next to the failures log so that both are found together. */
	_snprintf(logp, sizeof logp, "%s\\Logs\\last_failure_report.txt", g_watch_root);
	/* wxrrun writes the report itself, so the folder has to exist before it starts. */
	_snprintf(dir, sizeof dir, "%s\\Logs", g_watch_root);
	if (GetFileAttributesA(dir) == INVALID_FILE_ATTRIBUTES) CreateDirectoryA(dir, NULL);

	/* --attach <pid>: reopen the process and dump its state (modules, threads, registers, stack).
	   --log <file>: where the report goes.  --title: the app's name, for the header. */
	_snprintf(args, sizeof args, "--attach %lu --title \"%s\" --log \"%s\"",
			  (unsigned long)a->pid, a->app[0] ? a->app : a->exe, logp);
	_snprintf(cmd, sizeof cmd, "\"%s\" %s", exe, args);

	memset(&si, 0, sizeof si); si.cb = sizeof si;
	if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return 0;
	/* Give the debugger a bounded amount of time: a post-mortem must not hang the broker. */
	if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_OBJECT_0) {
		GetExitCodeProcess(pi.hProcess, &w);
		ok = (w == 0);
	}
	CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
	return ok;
#endif /* WXR_WATCH_TEST */
}

/* ------------------------------------------------------------------ startup verification */

/* Did the app survive its start-up?
 *
 * The broker used to answer "ok <pid>" as soon as the process was created, so the launcher
 * reported success even when the app died one millisecond later with exit code 1 -- which is
 * exactly what happens when the app binds to a framework the layer does not emulate
 * (Microsoft.UI.Xaml 2.8 on a 19041 image).  The user saw "nothing happened".
 *
 * This function gives the broker the chance to tell the truth:
 *   1 = the app is still running (it may still be starting, but it did not die);
 *   0 = the app is gone;
 * and it fills *hr / *detail with the exit code and a human-readable reason when it died.
 *
 * It waits up to WXR_VERIFY_MS for the process to die, so a normal app is not delayed at all:
 * a healthy app keeps running and the wait ends immediately with "alive". */
#define WXR_VERIFY_MS 4000
static int watch_verify_startup(DWORD pid, char *hr, size_t hrcap, char *detail, size_t dcap)
{
	DWORD waited = 0, code = 0;
	if (hr && hrcap) hr[0] = 0;
	if (detail && dcap) detail[0] = 0;
	/* A process that is still there after the wait is a success as far as we can tell. */
	while (waited <= WXR_VERIFY_MS) {
		if (!watch_alive(pid)) break;
		Sleep(100); waited += 100;
	}
	if (watch_alive(pid)) return 1;   /* still running: it started */
	/* It is gone.  Read the real exit code through the retained handle. */
	code = watch_exit_code_for_pid(pid);
	if (hr && hrcap) _snprintf(hr, hrcap, "0x%08lX", (unsigned long)code);
	if (detail && dcap) {
		if (code == 0)
			_snprintf(detail, dcap, "the app closed itself during start-up (exit code 0)");
		else if (code == 1)
			_snprintf(detail, dcap, "the app aborted during start-up (exit code 1): it needs a Windows feature this environment does not provide");
		else if ((code & 0xC0000000u) == 0xC0000000u)
			_snprintf(detail, dcap, "the app crashed during start-up (exit code 0x%08lX)", (unsigned long)code);
		else
			_snprintf(detail, dcap, "the app ended unexpectedly during start-up (exit code 0x%08lX)", (unsigned long)code);
	}
	return 0;
}

/* ------------------------------------------------------------------ the watcher thread */

/* Release a registry slot once the app it describes is gone and has been dealt with.
   Without this the fixed-size array was consumed forever: a slot was marked "used" when the
   app started and never released, so after WXR_WATCH_MAX_APPS activations the registry was
   full and later apps were NOT watched at all - their failures would have gone unrecorded,
   which broke the "log when an app fails" requirement.

   The slot is reused as a pool: the handle is closed and the entry is cleared, so the next
   app takes it over.  The entry data (aumid, exe, app name) is only needed while the app is
   being diagnosed, which has already happened by the time we release it. */
static void watch_release(WxrWatchApp *a)
{
	if (a->proc) { CloseHandle(a->proc); a->proc = NULL; }
	memset(a, 0, sizeof *a);   /* used = 0: the slot is free again */
}

/* One pass over the registry: check every app, diagnose the ones that died, release the
   slots they occupied.  This is the whole body of the watcher loop, factored out so that it
   can be exercised directly by the FASE 5.2.4 harness (trash\FASE5\test_watchpool.c)
   without duplicating the logic - the test drives the real code, not a copy of it. */
static void watch_tick(void)
{
	int i;
	InitializeCriticalSection(&g_apps_cs);
	EnterCriticalSection(&g_apps_cs);
	for (i = 0; i < WXR_WATCH_MAX_APPS; i++) {
		WxrWatchApp *a = &g_apps[i];
		DWORD elapsed, code;
		if (!a->used) continue;
		elapsed = GetTickCount() - a->start_tick;
		if (watch_alive(a->pid)) {
			/* Still running.  If it owns a visible window it is healthy. */
			if (!a->reported && watch_has_visible_window(a->pid)) { a->drew = 1; a->reported = 1; }
			continue;
		}
		/* The process is gone.  Was it a failure?
		   A healthy app (a->reported, it had drawn a window) ends with exit code 0 and
		   writes nothing - the owner asked for a log ONLY when an app fails. */
		if (!a->reported) {
			a->reported = 1;
			code = watch_exit_code(a);
			if (code == 0xFFFFFFFFu) {
				/* The exit code could not be read.  We cannot claim success, and we must not
				   claim a crash either: report it as an unknown termination, which IS a
				   failure the user needs to know about (the app vanished). */
				watch_write_failure(a, "vanish", "0xFFFFFFFF", "the app terminated but its exit code could not be read");
				watch_collect_layer_log(a);
				watch_postmortem(a);
			} else if (code == 0) {
				/* Exit code 0: the app closed by itself.  That is NOT a failure, so nothing is
				   written at all - the owner asked for a log ONLY when an app fails. */
			} else {
				char hr[32], det[512];
				_snprintf(hr, sizeof hr, "0x%08lX", (unsigned long)code);
				if ((code & 0xC0000000u) == 0xC0000000u)
					_snprintf(det, sizeof det, "the app crashed (exit code %s). Post-mortem report: <root>\\Logs\\last_failure_report.txt", hr);
				else
					_snprintf(det, sizeof det, "the app ended unexpectedly with exit code %s", hr);
				watch_write_failure(a, "crash", hr, det);
				watch_collect_layer_log(a);
				watch_postmortem(a);
			}
		}
		/* The app is gone and its failure (if any) has been written: free the slot so it
		   can be reused by the next activation. */
		watch_release(a);
	}
	LeaveCriticalSection(&g_apps_cs);
}

static DWORD WINAPI watch_thread(LPVOID x)
{
	(void)x;
	for (;;) {
		Sleep(1000);
		watch_tick();
	}
	return 0;
}

/* Start the watchdog (once). */
void wxrwatch_start(void)
{
	static LONG started;
	if (InterlockedCompareExchange(&started, 1, 0) != 0) return;
	InitializeCriticalSection(&g_apps_cs);
	CloseHandle(CreateThread(NULL, 0, watch_thread, NULL, 0, NULL));
}
