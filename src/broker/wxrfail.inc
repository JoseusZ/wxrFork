/* wxrfail.inc - the ONE writer of <root>\Logs\failures.log.
 *
 * Before this file there were two writers of the same file with two different formats:
 *   - the broker  (wxrsvc.c, svc_log_failure)   wrote "ts\tapp=..\taumid=..\texe=..\tphase=..\thr=..\t<detail>"
 *   - the watchdog (wxrwatch.inc, watch_write_failure) wrote the same, but the detail
 *     field carried the literal prefix "detail=".
 *
 * The field name is "hr=" (the HRESULT / exit code), as in the logs the layer already
 * writes (src\layer\wxrlog.c) and as in the records already produced before this file.
 * A file that is supposed to answer "why did this app fail?" must have ONE format, or
 * every parser has to know about both.  This file is that single writer; the broker and
 * the watchdog both call svc_log_failure() and nothing else writes the file.
 *
 * The format (tab separated, one line per failure):
 *
 *   <timestamp>\tapp=<name>\taumid=<aumid>\texe=<path>\tphase=<phase>\thr=<code>\tdetail=<text>
 *
 * The code field is "hr=" (the HRESULT / exit code) - exactly as src\layer\wxrlog.c
 * already writes it, so the two producers of a failure record agree.
 *
 * Fields are always present, in the same order, with the same names.  A field whose value
 * is unknown is written as "?" - never omitted, so a reader can index it blindly.
 *
 * Created for the FASE 6 diagnostics work, after real logs showed the two formats mixed. */

#ifndef WXRFAIL_INC
#define WXRFAIL_INC

/* The root the failure records are written under.  Set once at startup. */
static char g_fail_root[MAX_PATH] = "C:\\WXR";

static void fail_set_root(const char *root)
{
	if (root && *root) lstrcpynA(g_fail_root, root, MAX_PATH);
}

/* Build the full path of the failure log.  <root>\Logs\failures.log */
static void fail_log_path(char *out, size_t cap)
{
	if (!out || !cap) return;
	_snprintf(out, cap, "%s\\Logs\\failures.log", g_fail_root);
	out[cap - 1] = 0;
}

/* Replace the characters that would break the one-field-per-tab layout, in a VALUE.
   A tab becomes a space and a CR/LF becomes a slash, so a value can never split a
   field in two nor inject a bogus extra line. */
static void fail_sanitize(char *s)
{
	char *q;
	if (!s) return;
	for (q = s; *q; q++) {
		if (*q == '\t') *q = ' ';
		else if (*q == '\n' || *q == '\r') *q = '/';
	}
}

/* The failure record.
 *
 * app    - a readable name for the app ("Microsoft.WindowsStore", "Snipping Tool")
 * aumid  - the full AUMID, kept separately so nothing is lost
 * exe    - the executable, or "?" when the app never got to start
 * phase  - where it failed: activation / start / run
 * hr     - the HRESULT or exit code
 * detail - why, in plain language.  May be empty.
 *
 * This is the only function in the tree that writes <root>\Logs\failures.log. */
static void fail_write(const char *app, const char *aumid, const char *exe,
					   const char *phase, const char *hr, const char *detail)
{
	char dir[MAX_PATH], path[MAX_PATH], rec[8192], ts[40];
	char v_app[1024], v_aumid[1024], v_exe[MAX_PATH], v_phase[64], v_hr[64], v_detail[4096];
	SYSTEMTIME st;
	FILE *f;

	_snprintf(dir, sizeof dir, "%s\\Logs", g_fail_root); dir[MAX_PATH - 1] = 0;
	CreateDirectoryA(dir, NULL);
	fail_log_path(path, sizeof path);

	GetLocalTime(&st);
	_snprintf(ts, sizeof ts, "%04u-%02u-%02u %02u:%02u:%02u.%03u",
			  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
	ts[sizeof ts - 1] = 0;

	/* Every field is present and in the same order.  A value whose value is unknown is
	   written as "?" - never omitted, so a reader can index it blindly. */
	v_app[0] = v_aumid[0] = v_exe[0] = v_phase[0] = v_hr[0] = v_detail[0] = 0;
	if (app && *app) lstrcpynA(v_app, app, sizeof v_app);
	if (aumid && *aumid) lstrcpynA(v_aumid, aumid, sizeof v_aumid);
	if (exe && *exe) lstrcpynA(v_exe, exe, sizeof v_exe);
	if (phase && *phase) lstrcpynA(v_phase, phase, sizeof v_phase);
	if (hr && *hr) lstrcpynA(v_hr, hr, sizeof v_hr);
	if (detail && *detail) lstrcpynA(v_detail, detail, sizeof v_detail);
	fail_sanitize(v_app); fail_sanitize(v_aumid); fail_sanitize(v_exe);
	fail_sanitize(v_phase); fail_sanitize(v_hr); fail_sanitize(v_detail);

	_snprintf(rec, sizeof rec,
			  "%s\tapp=%s\taumid=%s\texe=%s\tphase=%s\thr=%s\tdetail=%s\n",
			  ts,
			  v_app[0] ? v_app : "?", v_aumid[0] ? v_aumid : "?",
			  v_exe[0] ? v_exe : "?", v_phase[0] ? v_phase : "?",
			  v_hr[0] ? v_hr : "?", v_detail[0] ? v_detail : "?");
	rec[sizeof rec - 1] = 0;

	f = fopen(path, "a");
	if (!f) return;
	fputs(rec, f);
	fclose(f);
}

#endif /* WXRFAIL_INC */
