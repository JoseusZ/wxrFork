/* wxrbroker.inc - app activation in the WXR broker (wxrsvc --wxr). Included by wxrsvc.c after L().
   Role: what Windows 10's activation service does for ApplicationActivationManager::ActivateApplication. wxr.exe (or any local client of
   the same user) sends "activate\t<AUMID>\t<arguments>" over the pipe \\.\pipe\wxr.broker.<session>; the broker looks the AUMID up in the
   root's registered packages and starts the app (wxrlaunch.inc). Reply: "ok <pid>" or "error <message>".
   Only packages registered in the root can be started; remote clients are refused; the pipe keeps the default DACL (this user, SYSTEM,
   administrators). Apps started here inherit VxKex from the broker. */
#include <stddef.h>
#define WXR_OUT(...) L(__VA_ARGS__)
#include "../launcher/wxrlaunch.inc"
#include "wxrwatch.inc"   /* the app watchdog: notices a failed app and writes down why (FASE 4) */

static char g_broker_root[MAX_PATH];

#ifdef WXR_BROKER_TEST
/* Test-only hook (FASE 5 / 5.2.6): the harness provides this.  It must start a process
   and return its pid (or 0 with a message in err), like wxr_start_exe does. */
static DWORD broker_test_start_exe(const char *exe, const char *args, char *err, int ecap);
#endif

/* How long the broker waits after an activation before it may consider itself idle.
   The race this prevents: the user activates an app, the broker starts it, the app needs a
   few hundred ms to appear in the process snapshot, and the idle thread - which had already
   counted zero apps - kills the broker in that window.  The app then dies with no broker
   to serve it and wxr activate answers "error ...".

   The grace window is a safety net, not the mechanism: the busy counter below is the
   mechanism.  Both are needed - the counter covers "the broker is serving a request right
   now", the window covers "the app was just started and is not in the snapshot yet". */
#ifndef WXR_BROKER_GRACE_MS
#define WXR_BROKER_GRACE_MS 120000        /* 2 minutes after the last activation */
#endif
/* The idle timeout grows every time the broker finds itself idle: 60 s, then 120 s, then
   240 s, up to the cap.  A user who opens an app every few minutes should not find the
   broker restarting under them; one who opened a single app and walked away should not leave
   a process behind for hours. */
#ifndef WXR_BROKER_IDLE_BASE_MS
#define WXR_BROKER_IDLE_BASE_MS 60000
#endif
#ifndef WXR_BROKER_IDLE_MAX_MS
#define WXR_BROKER_IDLE_MAX_MS 600000      /* 10 minutes */
#endif

/* Number of activation requests the broker is serving right now.  Incremented for the whole
   duration of broker_request() so the idle thread cannot decide to exit while a request is
   being handled.  An atomic counter: it is written by the broker thread and read by the
   idle thread. */
static volatile LONG g_broker_busy = 0;
/* The tick of the last activation, used for the grace window. */
static volatile LONG g_broker_last_activation = 0;
/* The effective timings, read from the environment when the idle thread starts.
   They are unsigned so they compare cleanly with the unsigned tick counters. */
static volatile LONG g_broker_grace_ms = WXR_BROKER_GRACE_MS;
static volatile DWORD g_broker_idle_limit = WXR_BROKER_IDLE_BASE_MS;
static volatile DWORD g_broker_idle_max = WXR_BROKER_IDLE_MAX_MS;
static DWORD broker_env_ms(const char *name, DWORD def)
{
    char buf[32]; DWORD v = 0; int i, n;
    n = GetEnvironmentVariableA(name, buf, (DWORD)sizeof buf);
    if (n <= 0 || n >= (int)sizeof buf) return def;
    for (i = 0; i < n && buf[i]; i++) { if (buf[i] < '0' || buf[i] > '9') return def; v = v * 10 + (DWORD)(buf[i] - '0'); }
    return v ? v : def;
}

static void broker_pipe_name(char *out, size_t cap)
{
    DWORD sid = 0; ProcessIdToSessionId(GetCurrentProcessId(), &sid);
    _snprintf(out, cap, "\\\\.\\pipe\\wxr.broker.%lu", (unsigned long)sid);
}

/* A readable name for the failure record.
 *
 * The AUMID is "PackageFamilyName!AppId", and for most Microsoft apps the AppId is the
 * literal string "App" - so taking the part after the '!' produced "app=App", which says
 * nothing at all when a dozen apps are installed.  The package family name IS the app's
 * identity ("Microsoft.ScreenSketch_8wekyb3d8bbwe"), so that is what we record.
 *
 * The AUMID is kept separately in the `aumid=` field, so nothing is lost.  Falls back to
 * the exe's file name when there is no AUMID at all. */
static const char *broker_app_name(const char *aumid, const char *exe)
{
    static char name[160];
    const char *base = aumid, *p;
    size_t n;
    name[0] = 0;
    if (aumid && *aumid) {
        /* the family name: everything before the '!' */
        for (p = aumid; *p; p++) if (*p == '!') { base = p; break; }
        n = (size_t)(base - aumid);
        if (n >= sizeof name) n = sizeof name - 1;
        if (n) { memcpy(name, aumid, n); name[n] = 0; return name; }
        /* no '!' at all: the AUMID is malformed, use it whole */
        lstrcpynA(name, aumid, sizeof name);
        if (name[0]) return name;
    }
    if (exe && *exe) {
        const char *e = strrchr(exe, '\\');
        lstrcpynA(name, e ? e + 1 : exe, sizeof name);
        if (name[0]) return name;
    }
    return "?";
}
static void broker_request(const char *req, char *reply, int cap)
{
    char aumid[400] = "", args[2000] = "", exe[MAX_PATH], server[200], err[600], full[2300]; const char *t1, *t2; DWORD pid;
    /* The idle thread watches this counter: while a request is being served the broker is
       not idle and cannot decide to stop.  It is the fix for the race where the broker
       killed itself while an activation was on its way. */
    InterlockedIncrement(&g_broker_busy);
    if (strncmp(req, "activate\t", 9)) { _snprintf(reply, cap, "error unknown request"); InterlockedDecrement(&g_broker_busy); return; }
    t1 = req + 9; t2 = strchr(t1, '\t');
    if (t2) { int n = (int)(t2 - t1); if (n >= (int)sizeof aumid) n = sizeof aumid - 1; memcpy(aumid, t1, n); aumid[n] = 0; lstrcpynA(args, t2 + 1, sizeof args); }
    else lstrcpynA(aumid, t1, sizeof aumid);
    if (!wxr_resolve_aumid(g_broker_root, aumid, exe, server, err, sizeof err)) { L("activate %s: %s", aumid, err); svc_log_failure(broker_app_name(aumid, NULL), aumid, "?", "activation", "0x80004005", err); _snprintf(reply, cap, "error %s", err); InterlockedDecrement(&g_broker_busy); return; }
    _snprintf(full, sizeof full, "%s%s%s", server, args[0] ? " " : "", args);
#ifdef WXR_BROKER_TEST
    /* Test-only hook (FASE 5 / 5.2.6).  Starting a real app needs the whole extracted
       Win10 environment: VxKex enabled for that exact exe path (an IFEO registry entry),
       <root>\Layer\wxrsys.dll in place, and a package that was really installed.  The
       harness cannot provide that, so it replaces ONLY the launch with a stub that starts
       a plain process.  Everything else on this path - the AUMID resolution, the watch
       registration, the reply format, the busy counter - is the production code.
       The guard is never defined in the real build, so the shipped broker is untouched. */
    pid = broker_test_start_exe(exe, full, err, sizeof err);
#else
    pid = wxr_start_exe(g_broker_root, exe, full, 0, NULL, err, sizeof err);
#endif
    if (!pid) { L("activate %s: %s", aumid, err); svc_log_failure(broker_app_name(aumid, exe), aumid, exe, "start", "0x80004005", err); _snprintf(reply, cap, "error %s", err); InterlockedDecrement(&g_broker_busy); return; }
    /* the app is running: the watchdog watches it and will write down why it died, if it does */
    wxrwatch_add(pid, aumid, exe, broker_app_name(aumid, exe));
    /* Start the grace window from now: the app has just been launched and needs a moment to
       show up in the process snapshot. */
    InterlockedExchange(&g_broker_last_activation, (LONG)GetTickCount());
    L("activate %s -> %s (pid %lu)", aumid, exe, (unsigned long)pid);
    /* Verify the start-up before answering.  The process existing is not the same as the app
       working: an app that binds to a framework the layer does not emulate (Microsoft.UI.Xaml
       2.8 on a 19041 image) aborts with exit code 1 right away, and the user would see a
       successful activation followed by nothing at all.  A healthy app keeps running, so the
       wait costs nothing in the normal case. */
    { char vhr[32], vdet[512];
      if (!watch_verify_startup((DWORD)pid, vhr, sizeof vhr, vdet, sizeof vdet)) {
          char msg[700];
          _snprintf(msg, sizeof msg, "%s (%s). The details are in %s\\Logs\\failures.log", vdet, aumid, g_broker_root);
          L("activate %s: the app died during start-up: %s", aumid, vdet);
          svc_log_failure(broker_app_name(aumid, exe), aumid, exe, "startup", vhr, vdet);
          _snprintf(reply, cap, "error %s", msg);
          InterlockedDecrement(&g_broker_busy);
          return; } }
    _snprintf(reply, cap, "ok %lu", (unsigned long)pid);
    InterlockedDecrement(&g_broker_busy);
}
static DWORD WINAPI broker_thread(LPVOID x)
{
    char name[100]; (void)x; broker_pipe_name(name, sizeof name);
    L("activation endpoint %s", name);
    for (;;) {
        HANDLE p = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | 0x8 /* PIPE_REJECT_REMOTE_CLIENTS */,
                                    PIPE_UNLIMITED_INSTANCES, 4096, 4096, 0, NULL);
        char req[4096], reply[1024]; DWORD n = 0;
        if (p == INVALID_HANDLE_VALUE) { L("CreateNamedPipe failed %lu", GetLastError()); Sleep(1000); continue; }
        if (ConnectNamedPipe(p, NULL) || GetLastError() == ERROR_PIPE_CONNECTED) {
            if (ReadFile(p, req, sizeof req - 1, &n, NULL)) { req[n] = 0; broker_request(req, reply, sizeof reply); WriteFile(p, reply, (DWORD)strlen(reply), &n, NULL); FlushFileBuffers(p); } }
        DisconnectNamedPipe(p); CloseHandle(p);
    }
    return 0;
}
/* idle exit: once no process from <root>\WindowsApps has run for a while (and the broker itself is older than that), the broker stops, wxr.exe
   starts it again on the next activation. Counts every WXR app, also the ones wxrrun starts. WXR_BROKER_STAY=1 keeps it running. */
#include <tlhelp32.h>

static int broker_apps_running(void) {
    char dir[MAX_PATH + 16]; size_t dl; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32 pe; int n = 0;
    BOOL (WINAPI *qfp)(HANDLE, DWORD, LPSTR, PDWORD) = (BOOL (WINAPI *)(HANDLE, DWORD, LPSTR, PDWORD))GetProcAddress(GetModuleHandleA("kernel32.dll"), "QueryFullProcessImageNameA");
    if (s == INVALID_HANDLE_VALUE || !qfp) return 1;   /* cannot tell: stay */
    _snprintf(dir, sizeof dir, "%s\\WindowsApps\\", g_broker_root); dl = strlen(dir);
    pe.dwSize = sizeof pe;
    if (Process32First(s, &pe)) do { HANDLE p; char img[MAX_PATH]; DWORD il = MAX_PATH;
        if (pe.th32ProcessID == GetCurrentProcessId() || !(p = OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION */, FALSE, pe.th32ProcessID))) continue;
        if (qfp(p, 0, img, &il) && !_strnicmp(img, dir, dl)) n++;
        CloseHandle(p); } while (!n && Process32Next(s, &pe));
    CloseHandle(s); return n; }

/* Is the broker allowed to consider itself idle right now?
   Three conditions must all hold:
     1. no activation request is being served (g_broker_busy == 0);
     2. the grace window since the last activation has elapsed;
     3. no WXR app is running.
   The first two close the activation race; the third is the original condition.
   The idle thread applies this logic inline, so the decision is made in one place. */
#define BROKER_IN_GRACE_WINDOW() \
    ((DWORD)(GetTickCount() - (DWORD)g_broker_last_activation) < (DWORD)g_broker_grace_ms)

static DWORD WINAPI broker_idle_thread(LPVOID x) {
    DWORD idle = 0; DWORD limit; DWORD grace; (void)x;
    /* The timings can be tuned from the environment (milliseconds):
         WXR_BROKER_GRACE_MS   how long to wait after an activation before allowing an exit
         WXR_BROKER_IDLE_MS    the first idle window
         WXR_BROKER_IDLE_MAX_MS  the cap the idle window grows to
       The defaults are the compiled-in ones; the environment only overrides them. */
    grace = broker_env_ms("WXR_BROKER_GRACE_MS", WXR_BROKER_GRACE_MS);
    limit = broker_env_ms("WXR_BROKER_IDLE_MS", WXR_BROKER_IDLE_BASE_MS);
    g_broker_grace_ms = grace;
    g_broker_idle_limit = limit;
    g_broker_idle_max = broker_env_ms("WXR_BROKER_IDLE_MAX_MS", WXR_BROKER_IDLE_MAX_MS);
    if (g_broker_idle_limit > g_broker_idle_max) g_broker_idle_limit = g_broker_idle_max;
    for (;;) { Sleep(10000);
        /* Any sign of work resets the countdown: a request being served, or a WXR app running. */
        if (g_broker_busy != 0 || broker_apps_running()) { idle = 0; continue; }
        /* The grace window: an app that was just launched needs a moment to appear in the
           process snapshot, so the broker does not judge the idle state before that.
           The window and the idle countdown use the SAME clock (the time since the last
           activation), so the guarantee is simple and absolute: the broker never stops less
           than the grace window after the last activation, and never less than `limit`
           after the last sign of work. */
        if (BROKER_IN_GRACE_WINDOW()) { idle = 0; continue; }
        idle += 10000;
        if (idle < g_broker_idle_limit) continue;
        /* The broker has been idle long enough.  Grow the next idle window so that a user
           who keeps coming back does not find the broker restarting under them. */
        if (g_broker_idle_limit < g_broker_idle_max) {
            g_broker_idle_limit *= 2;
            if (g_broker_idle_limit > g_broker_idle_max) g_broker_idle_limit = g_broker_idle_max;
        }
        { HANDLE e = OpenEventA(EVENT_MODIFY_STATE, FALSE, "Local\\wxrsvc.stop"); L("no WXR app running for %lu s: broker exits", (unsigned long)(idle / 1000)); if (e) { SetEvent(e); CloseHandle(e); } return 0; } } }
static void broker_start(const char *root) {
    lstrcpynA(g_broker_root, root, MAX_PATH);
    wxrwatch_set_root(root);   /* the watchdog writes <root>\Logs\failures.log */
    wxrwatch_start();          /* and watches every app the broker launches */
    CloseHandle(CreateThread(NULL, 0, broker_thread, NULL, 0, NULL));
    if (!GetEnvironmentVariableA("WXR_BROKER_STAY", NULL, 0)) CloseHandle(CreateThread(NULL, 0, broker_idle_thread, NULL, 0, NULL)); }
