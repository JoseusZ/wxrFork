/* wxrlog.h - shared declarations for the WXR failure-diagnostic log.
   Kept in one header so the layer (wxrsys.c), the stub (rt_core.c), the dcomp shim (comp_core.c)
   and the broker/launcher all agree on the same format, the same ring buffer and the same
   rotation policy.  x64 only. */
#ifndef WXRLOG_H
#define WXRLOG_H

#include <windows.h>

/* ---- log tags -------------------------------------------------------------
   The first token of every message.  Used to decide (a) whether a line is a
   failure worth persisting and (b) how it is presented. */
#define WXR_T_ERR     "[err]"      /* a call failed (HRESULT / GetLastError)            */
#define WXR_T_UNIMPL  "[unimpl]"   /* an API nobody implements was called                */
#define WXR_T_SHELL   "[shell]"    /* activation / shell plumbing                       */
#define WXR_T_LDR     "[ldr]"      /* loader layer                                      */
#define WXR_T_STUB    "[stub]"     /* an inert stand-in was used                        */
#define WXR_T_FAIL    "[fail]"     /* the app failed: the failure record itself        */

/* ---- failure-only mode ----------------------------------------------------
   WXR_LOGFAIL_ONLY is the Retail behaviour demanded by the project owner:
   nothing at all is written to disk while the app works; the moment the app
   fails, the buffered context plus the failure record are written.
   Define it to 0 to get the classic "always log" behaviour. */
#ifndef WXR_LOGFAIL_ONLY
#  ifdef WXR_RETAIL
#    define WXR_LOGFAIL_ONLY 1
#  else
#    define WXR_LOGFAIL_ONLY 0
#  endif
#endif

/* Ring buffer: how many recent lines are kept in memory so that, if the app
   dies, the lines that led to the death are available.  256 lines x 256 chars
   is 64 KB - negligible, and it is the *only* memory cost in failure-only mode. */
#define WXR_RING_LINES  256
#define WXR_RING_LINE   256

/* Rotation: a log file is rotated once it passes WXR_LOG_MAX_BYTES, keeping
   WXR_LOG_MAX_FILES generations (name.log, name.log.1, name.log.2, ...). */
#define WXR_LOG_MAX_BYTES (2u * 1024u * 1024u)
#define WXR_LOG_MAX_FILES 3

#ifdef __cplusplus
extern "C" {
#endif

/* Record a line in the log.  The message is formatted into a caller-provided
   buffer; `tag` is one of the WXR_T_* constants and may be NULL. */
void wxr_log_line(const char *tag, const char *msg);

/* Flush the in-memory ring to the log file (only meaningful in failure-only
   mode; in always-log mode the lines were already written). */
void wxr_log_flush_ring(void);

/* Write one line to <root>\Logs\failures.log.  Every field is plain text so
   the file stays greppable; the format is documented in trash\FASE4-*.md. */
void wxr_log_failure(const char *app, const char *aumid, const char *exe,
					 const char *phase, const char *hr, const char *detail);

/* Root of the WXR installation ("" if unknown).  Set once at startup. */
void wxr_log_set_root(const char *root);
const char *wxr_log_root(void);

/* Path of the current process' own log file (wxrsys.log next to the exe). */
void wxr_log_self_path(char *out, size_t cap);

#ifdef __cplusplus
}
#endif
#endif /* WXRLOG_H */
