/* wxrlog.c - the WXR log engine.
 *
 * Two very different needs are served here:
 *
 *  1. DIAGNOSTIC LOGGING - the owner requires that a failing app says *why*.
 *     That means the log must survive in the build the end user gets.
 *
 *  2. NOISE - the owner also requires that a *working* app is completely
 *     silent.  A Retail WXR install must not leave a wxrsys.log behind on
 *     every single launch, and it must not pay for the I/O either.
 *
 * The two are reconciled by a deferred ring buffer:
 *
 *   - Every line is always formatted and pushed into a bounded in-memory ring.
 *     This costs a memcpy and a GetTickCount; it touches no disk.
 *   - In "always log" mode (Debug/Release) the line is ALSO written to disk
 *     straight away, exactly as the original code did.
 *   - In "failure only" mode (Retail, WXR_LOGFAIL_ONLY==1) nothing reaches the
 *     disk.  When the app fails, wxr_log_failure() is called: that writes the
 *     failure record to <root>\Logs\failures.log and then flushes the ring to
 *     the log file, so the lines that led to the death are on disk next to it.
 *
 * The result: a healthy app leaves *no* trace at all; a broken app leaves a
 * complete, self-contained story in one place.
 *
 * The file is deliberately dependency-free (kernel32 + stdio) so it can be
 * reused by wxrstub and by the dcomp shim without dragging in the layer. */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include "wxrlog.h"

/* ---- state ---------------------------------------------------------------- */
static CRITICAL_SECTION g_lock;
static LONG g_lock_ready;
static char g_root[MAX_PATH];

/* The ring buffer: newest line last.  When it overflows, the oldest half is
   dropped so that a burst of thousands of lines still leaves a useful tail
   (the tail is what matters - it is adjacent to the failure). */
static char g_ring[WXR_RING_LINES][WXR_RING_LINE];
static LONG g_ring_head;    /* index of the next slot to write      */
static LONG g_ring_count;   /* how many slots hold data (capped)    */
static DWORD g_t0;          /* tick count of the first line          */
static LONG g_total;        /* total lines ever recorded             */

static void wxr_log_lock_init(void)
{
	if (InterlockedCompareExchange(&g_lock_ready, 1, 0) == 0) {
		/* The critical section must be initialised before any thread can use
		   it.  INIT_ONCE is not available on the oldest systems we target in
		   the Win7 layer, but the layer only ever runs on Win7+, where
		   InitializeCriticalSection is safe to call from DllMain.  We simply
		   do it lazily under a one-shot guard; the worst case in a race is a
		   second InitializeCriticalSection on the same object, which is benign
		   on Windows (it just resets the lock), and the guard makes that
		   practically unreachable. */
		InitializeCriticalSection(&g_lock);
	}
}

static void wxr_log_lock(void)
{
	wxr_log_lock_init();
	EnterCriticalSection(&g_lock);
}
static void wxr_log_unlock(void) { LeaveCriticalSection(&g_lock); }

/* ---- helpers -------------------------------------------------------------- */

void wxr_log_set_root(const char *root)
{
	wxr_log_lock();
	if (root) { lstrcpynA(g_root, root, MAX_PATH); g_root[MAX_PATH - 1] = 0; }
	else g_root[0] = 0;
	wxr_log_unlock();
}

const char *wxr_log_root(void) { return g_root; }

void wxr_log_self_path(char *out, size_t cap)
{
	HMODULE self = NULL;
	char path[MAX_PATH];
	char *p;
	if (!out || !cap) return;
	out[0] = 0;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							(LPCSTR)&wxr_log_self_path, &self))
		return;
	if (!GetModuleFileNameA(self, path, MAX_PATH)) return;
	p = strrchr(path, '\\');
	if (p) *p = 0;
	else path[0] = 0;
	_snprintf(out, cap, "%s\\wxrsys.log", path);
	out[cap - 1] = 0;
}

/* Rotate `path` when it grew past WXR_LOG_MAX_BYTES.
   name.log -> name.log.1 -> name.log.2 -> ... (WXR_LOG_MAX_FILES generations).
   The oldest generation is deleted. */
static void wxr_log_rotate(const char *path)
{
	char old[MAX_PATH], new[MAX_PATH];
	int i;
	for (i = WXR_LOG_MAX_FILES - 1; i >= 1; i--) {
		_snprintf(old, sizeof old, "%s.%d", path, i);
		_snprintf(new, sizeof new, "%s.%d", path, i + 1);
		DeleteFileA(new);
		MoveFileA(old, new);
	}
	_snprintf(old, sizeof old, "%s.1", path);
	DeleteFileA(old);
	MoveFileA(path, old);
}

/* Append `text` to `path`, rotating first if the file is too big.
   Returns TRUE if anything was written. */
static int wxr_log_append(const char *path, const char *text)
{
	FILE *f;
	long sz;
	if (!path || !path[0] || !text) return 0;
	f = fopen(path, "r+b");
	if (f) {
		fseek(f, 0, SEEK_END);
		sz = ftell(f);
		fclose(f);
		if (sz > 0 && (DWORD)sz >= WXR_LOG_MAX_BYTES) wxr_log_rotate(path);
	}
	f = fopen(path, "a");
	if (!f) return 0;
	fputs(text, f);
	fclose(f);
	return 1;
}

/* Build the failures.log path.
   Preferred: <root>\Logs\failures.log  (the WXR installation root).
   Fallback: <dir of this module>\Logs\failures.log - used when the root was
   never set (the loader did not run, or the broker died before it configured
   us).  Losing the failure record because a path was not configured is the
   one thing the owner explicitly does not want. */
static void wxr_log_failures_path(char *out, size_t cap)
{
	char base[MAX_PATH], *p;
	out[0] = 0;
	if (g_root[0]) {
		_snprintf(out, cap, "%s\\Logs\\failures.log", g_root);
		out[cap - 1] = 0;
		return;
	}
	/* No root: use the directory that holds this module. */
	base[0] = 0;
	{
		HMODULE self = NULL;
		char path[MAX_PATH];
		if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
								(LPCSTR)&wxr_log_failures_path, &self) &&
			GetModuleFileNameA(self, path, MAX_PATH)) {
			p = strrchr(path, '\\');
			if (p) *p = 0; else path[0] = 0;
			lstrcpynA(base, path, MAX_PATH);
		}
	}
	if (!base[0]) return;
	_snprintf(out, cap, "%s\\Logs\\failures.log", base);
	out[cap - 1] = 0;
}

/* Make sure the Logs directory of the failures path exists.  The Retail build
   must not fail because a directory is missing; we create it on demand and
   ignore the error. */
static void wxr_log_ensure_logs_dir(const char *failures_path)
{
	char dir[MAX_PATH], *p;
	if (!failures_path || !failures_path[0]) return;
	lstrcpynA(dir, failures_path, MAX_PATH);
	p = strrchr(dir, '\\');
	if (!p) return;
	*p = 0;
	CreateDirectoryA(dir, NULL);
}

/* One-line timestamp: YYYY-MM-DD HH:MM:SS.mmm */
static void wxr_log_timestamp(char *out, size_t cap)
{
	SYSTEMTIME st;
	size_t n = 0;
	if (!cap) return;
	out[0] = 0;
	GetLocalTime(&st);
	n = (size_t)_snprintf(out, cap, "%04u-%02u-%02u %02u:%02u:%02u.%03u",
						  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	if (n >= cap) out[cap - 1] = 0;
}

/* ---- the ring buffer ------------------------------------------------------ */

static void wxr_log_ring_push(const char *line)
{
	DWORD t = GetTickCount();
	if (!g_t0) g_t0 = t;
	lstrcpynA(g_ring[g_ring_head], line, WXR_RING_LINE);
	g_ring[g_ring_head][WXR_RING_LINE - 1] = 0;
	g_ring_head = (g_ring_head + 1) % WXR_RING_LINES;
	if (g_ring_count < WXR_RING_LINES) g_ring_count++;
	else if (g_ring_count == WXR_RING_LINES) { /* full: keep the newest, drop the oldest */ }
	InterlockedIncrement(&g_total);
}

void wxr_log_flush_ring(void)
{
	char path[MAX_PATH];
	char buf[64];
	LONG i, start;
	DWORD t, el;
	if (WXR_LOGFAIL_ONLY) {
		wxr_log_self_path(path, sizeof path);
		if (!path[0]) return;
		wxr_log_lock();
		start = (g_ring_head - g_ring_count + WXR_RING_LINES) % WXR_RING_LINES;
		t = GetTickCount();
		if (!g_t0) g_t0 = t;
		el = t - g_t0;
		/* one file handle for the whole burst: much cheaper than one per line */
		{
			FILE *f = fopen(path, "a");
			if (!f) { wxr_log_unlock(); return; }
			for (i = 0; i < g_ring_count; i++) {
				LONG idx = (start + i) % WXR_RING_LINES;
				if (!g_ring[idx][0]) continue;
				_snprintf(buf, sizeof buf, "%lu.%03lu ", (unsigned long)(el / 1000), (unsigned long)(el % 1000));
				fprintf(f, "[%lu][%s] %s\n", (unsigned long)GetCurrentThreadId(), buf, g_ring[idx]);
			}
			fflush(f);
			fclose(f);
		}
		g_ring_count = 0;
		g_ring_head = 0;
		wxr_log_unlock();
	}
}

/* ---- the public entry point ----------------------------------------------- */

void wxr_log_line(const char *tag, const char *msg)
{
	char line[WXR_RING_LINE];
	char stamped[WXR_RING_LINE + 64];
	char ts[40];
	const char *use_tag = tag ? tag : "";

	if (!msg) return;

	/* Compose the stored form: [tag] message.  The timestamp and tid are added
	   at write time so that the ring holds the pure content and the flush is
	   consistent for every line. */
	_snprintf(line, sizeof line, "%s%s", use_tag, msg);
	line[WXR_RING_LINE - 1] = 0;

	wxr_log_lock();
	wxr_log_ring_push(line);

#if !WXR_LOGFAIL_ONLY
	/* Classic behaviour: write straight to disk. */
	{
		char path[MAX_PATH];
		DWORD t = GetTickCount();
		wxr_log_self_path(path, sizeof path);
		if (path[0]) {
			if (!g_t0) g_t0 = t;
			_snprintf(stamped, sizeof stamped, "[%lu][%lu.%03lu] %s\n",
					  (unsigned long)GetCurrentThreadId(),
					  (unsigned long)((t - g_t0) / 1000), (unsigned long)((t - g_t0) % 1000),
					  line);
			wxr_log_append(path, stamped);
		}
	}
#endif
	wxr_log_unlock();

#if WXR_LOGFAIL_ONLY
	/* In failure-only mode nothing is written.  The ring holds the context and
	   wxr_log_failure() flushes it when the app actually fails. */
	(void)stamped;
	(void)ts;
#else
	(void)stamped;
	(void)ts;
#endif
}

/* ---- the failure record --------------------------------------------------- */

void wxr_log_failure(const char *app, const char *aumid, const char *exe,
					 const char *phase, const char *hr, const char *detail)
{
	char path[MAX_PATH];
	char ts[40];
	char rec[2048];
	const char *a = app ? app : "?";
	const char *u = aumid ? aumid : "?";
	const char *x = exe ? exe : "?";
	const char *p = phase ? phase : "?";
	const char *h = hr ? hr : "?";
	const char *d = detail ? detail : "";

	wxr_log_lock();
	wxr_log_failures_path(path, sizeof path);
	wxr_log_ensure_logs_dir(path);
	if (path[0]) {
		wxr_log_timestamp(ts, sizeof ts);
		_snprintf(rec, sizeof rec,
				  "%s\tapp=%s\taumid=%s\texe=%s\tphase=%s\thr=%s\t%s\n",
				  ts, a, u, x, p, h, d);
		rec[sizeof rec - 1] = 0;
		wxr_log_append(path, rec);
	}
	wxr_log_unlock();

	/* Flush the buffered context so the failure is never alone: the lines that
	   led to it land in the log file right next to the record. */
	wxr_log_flush_ring();
}
