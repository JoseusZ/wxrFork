/* wxrwait.inc - WaitForMultipleObjectsEx on I/O completion ports. Included by wxrsys.c.
   Win10 lets a thread wait on an I/O completion port handle (signaled while packets are queued; CoreMessaging waits on its port);
   Win7's IoCompletion object is not waitable and WaitFor* returns WAIT_OBJECT_0 at once. Emulated: the other handles are waited on in
   1 ms slices and the port's depth is polled. */

/* The polling slice, in milliseconds.  Overridable from the environment so the behaviour
   can be tuned on a live system without a rebuild (see WXR_WAIT_SLICE_* in wxrwait.inc). */
#ifndef WXR_WAIT_SLICE_MS
#define WXR_WAIT_SLICE_MS 1             /* finite timeout: the latency contract */
#endif
#ifndef WXR_WAIT_SLICE_IDLE
#define WXR_WAIT_SLICE_IDLE 15          /* INFINITE + normal handles to wait on */
#endif
#ifndef WXR_WAIT_SLICE_INFINITE
#define WXR_WAIT_SLICE_INFINITE 50       /* INFINITE and nothing else to wait on */
#endif

/* Read a millisecond timing from the environment, falling back to the compiled-in default.
   The value is read once and cached, so the override costs nothing in the steady state
   (this sits on a hot path: every IoCompletion wait in every app thread).
   A malformed or zero value is ignored (the default is kept): a bad environment variable
   must never turn into a busy loop. */
typedef enum { WS_SLICE_FINITE = 0, WS_SLICE_INFINITE = 1, WS_SLICE_IDLE = 2, WS_SLICE_COUNT } WaitSlice_;
static DWORD wait_slice_ms(WaitSlice_ which) {
  static LONG cached[WS_SLICE_COUNT]; static LONG init;
  static const char *names[WS_SLICE_COUNT];
  static DWORD defs[WS_SLICE_COUNT];
  char buf[16];
  if (!init) {
    names[WS_SLICE_FINITE]   = "WXR_WAIT_SLICE_MS";
    names[WS_SLICE_INFINITE] = "WXR_WAIT_SLICE_INFINITE";
    names[WS_SLICE_IDLE]     = "WXR_WAIT_SLICE_IDLE";
    defs[WS_SLICE_FINITE]   = WXR_WAIT_SLICE_MS;
    defs[WS_SLICE_INFINITE] = WXR_WAIT_SLICE_INFINITE;
    defs[WS_SLICE_IDLE]     = WXR_WAIT_SLICE_IDLE;
    init = 1;
  }
  if (cached[which]) return (DWORD)cached[which];
  { DWORD v = defs[which];
    if (GetEnvironmentVariableA(names[which], buf, sizeof buf)) { DWORD t = (DWORD)strtoul(buf, NULL, 10); if (t) v = t; }
    cached[which] = (LONG)v;
    return v; }
}

typedef NTSTATUS (NTAPI *PFN_QObj)(HANDLE, ULONG, PVOID, ULONG, PULONG);
static void obj_type_name(HANDLE h, char *out, size_t n) {
  static PFN_QObj q; unsigned char buf[256]; ULONG len = 0; NTSTATUS st;
  if (!q) q = (PFN_QObj)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryObject");
  out[0] = 0; if (!q) { strncpy(out, "?", n); return; }
  st = q(h, 2, buf, sizeof buf, &len);   /* ObjectTypeInformation: UNICODE_STRING TypeName first */
  if (st) { _snprintf(out, n, "qobj=0x%08lX", (unsigned long)st); return; }
  { USHORT l = *(USHORT *)buf / 2; WCHAR *w = *(WCHAR **)(buf + 8); size_t i; for (i = 0; i < l && i + 1 < n; i++) out[i] = (char)w[i]; out[i] = 0; }
}
static int depth_of_iocp(HANDLE h) {
  static PFN_QObj q; ULONG info[1] = {0}, len = 0; NTSTATUS st;   /* IO_COMPLETION_BASIC_INFORMATION is a single LONG Depth */
  if (!q) q = (PFN_QObj)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryIoCompletion");
  st = q ? q(h, 0 /*IoCompletionBasicInformation*/, info, sizeof info, &len) : (NTSTATUS)0xC0000002;
  return st == 0 && info[0] > 0;
}
__declspec(dllexport) DWORD WINAPI WaitForMultipleObjectsEx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL alert) {
  typedef DWORD (WINAPI *F)(DWORD, const HANDLE *, BOOL, DWORD, BOOL); static F f; static LONG logged;
  HANDLE oh[64]; DWORD map[64], no = 0, ni = 0, i, r, t0; char isio[64];
  if (!f) f = (F)GetProcAddress(GetModuleHandleA("kernel32.dll"), "WaitForMultipleObjectsEx");
  if (all || !n || n > 64) return f(n, h, all, ms, alert);
  for (i = 0; i < n; i++) {
    char tn[32]; obj_type_name(h[i], tn, sizeof tn); isio[i] = !strcmp(tn, "IoCompletion");
    if (isio[i]) ni++; else { oh[no] = h[i]; map[no++] = i; }
  }
  if (!ni) return f(n, h, all, ms, alert);
  if (InterlockedIncrement(&logged) <= 5) slog("[wait] WFMO emulating IoCompletion wait: n=%lu iocp=%lu ms=%lu", n, ni, ms);
  t0 = GetTickCount();
  /* The polling slice.  A finite timeout has a latency contract: the caller expects to be
     woken as soon as the handle signals, so the slice stays short (1 ms).  An INFINITE
     timeout has no such contract - the caller is waiting for something that may never come -
     so the slice can be long, and the CPU is not burnt at 1000 wakeups per second per
     waiting thread.  This matters for the apps that park several threads on CoreMessaging
     completion ports for their whole lifetime (the Store's skeleton page, WinUI 3's
     dispatcher): at 1 ms each of them kept a core busy for the whole session.
     The slice only lengthens while nothing is signalled; the moment a handle fires the
     real wait returns immediately, so the wake-up latency is unchanged.
       WXR_WAIT_SLICE_MS        the slice used with a finite timeout (default 1 ms)
       WXR_WAIT_SLICE_INFINITE  the slice used with INFINITE and no normal handle (default 50 ms)
       WXR_WAIT_SLICE_IDLE      the slice used with INFINITE and normal handles (default 15 ms)
     The 15 ms case keeps the handles responsive: the normal handles are still waited on with
     a real kernel wait, so the slice only bounds how fast the IoCompletion depth is re-checked. */
  { DWORD slice = wait_slice_ms(WS_SLICE_FINITE);
    if (ms == INFINITE) slice = no ? wait_slice_ms(WS_SLICE_INFINITE) : wait_slice_ms(WS_SLICE_IDLE);
    if (slice < 1) slice = 1;
    for (;;) {
      for (i = 0; i < n; i++) if (isio[i] && depth_of_iocp(h[i])) return i;
      if (no) {
        r = f(no, oh, FALSE, slice, alert);
        if (r < no) return map[r];
        if (r >= WAIT_ABANDONED_0 && r < WAIT_ABANDONED_0 + no) return WAIT_ABANDONED_0 + map[r - WAIT_ABANDONED_0];
        if (r != WAIT_TIMEOUT) return r;
      } else if (SleepEx(slice, alert) == WAIT_IO_COMPLETION) return WAIT_IO_COMPLETION;
      if (ms != INFINITE && GetTickCount() - t0 >= ms) return WAIT_TIMEOUT;
    } }
}
