/* store.inc - "wxrpkg store <ProductId | PackageFamilyName>": fetch a product's packages from Microsoft's delivery service and
 * install them (what Win10's InstallService does for the Store's Get / update, for free unencrypted packages). Part of wxrpkg.c.
 *
 * The chain:
 *   1. catalogue  GET displaycatalog.mp.microsoft.com/v7.0/products/<id>   (or .../products/lookup?alternateId=PackageFamilyName&Value=..)
 *                 -> "WuCategoryId", "PackageFamilyName", "ProductTitle"
 *   2. cookie     POST fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx  GetCookie -> <EncryptedData>
 *   3. sync       POST same URL, SyncUpdates filtered to the category: every package of the product and of its frameworks, all
 *                 versions and architectures. <NewUpdates><UpdateInfo> = identity + PackageMoniker (downloadable ones carry
 *                 <SecuredFragment>); <ExtendedUpdateInfo><Update> = their <File FileName Digest Size InstallerSpecificIdentifier>.
 *   4. file URL   POST .../client.asmx/secured  GetExtendedUpdateInfo2(UpdateID, RevisionNumber) -> <FileLocation><FileDigest><Url>
 *   5. download   plain HTTP from the CDN; the package's own block map is verified by the normal install (cmd_add).
 * No account and no device ticket is sent: the WindowsUpdateTicketsToken carries an empty <User />, which the service accepts for
 * free packages. Encrypted packages (.eappx / .emsix: paid or protected content) are never chosen; they need the Store's licensing.
 *
 * The SyncUpdates request body is <layer>\data\wu_sync_request.xml: WUIDRequest.xml of StoreLib (github.com/StoreDev/StoreLib,
 * MPL-2.0; licence in <layer>\licenses\storelib), a captured Windows Update client request with placeholders {0} cookie,
 * {1} category id, {2} ticket. It is data, kept unmodified.
 * Progress for a caller that drives this as a child process (--progress): lines "@state <word>", "@bytes <done> <total>". */
#include <winhttp.h>

#define FE3_URL L"https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx"
static int g_progress;
/* --lines: the GUI installer wants the same event stream as "wxrsetup --lines".
   st_state() is the one place that already knows what the Store step is, so it is
   the natural place to translate it into the machine-readable form. */
static void st_state(const char *s) {
    if (g_progress) { printf("@state %s\n", s); fflush(stdout); }
    if (g_lines) {
        if (!strcmp(s, "download")) lines_prog(10, L"download");
        else if (!strcmp(s, "install")) lines_prog(60, L"install");
        else if (!strcmp(s, "done")) lines_prog(100, L"done");
        else if (!strcmp(s, "failed")) lines_out(L"FAIL", L"the Store could not deliver the app");
    }
}

/* ---- HTTP: GET or POST; the answer goes to *body (malloc, 0-terminated) or into the file `out` ---- */
typedef struct { ULONGLONG done, total; DWORD last; } StProg;
static int st_http(const WCHAR *url, const char *post, const WCHAR *ctype, char **body, DWORD *blen, HANDLE out, ULONGLONG expect, WCHAR *why) {
    URL_COMPONENTS uc; WCHAR host[256], path[4096]; HINTERNET ses = NULL, con = NULL, req = NULL; DWORD status = 0, sl = sizeof status, n, w, prot = 0x00000800 | 0x00000200;   /* TLS 1.2 | 1.1: off by default in Win7's WinHTTP */
    char *buf = NULL; DWORD cap = 0, len = 0; int ok = 0; StProg pg; BYTE chunk[65536];
    memset(&uc, 0, sizeof uc); uc.dwStructSize = sizeof uc; uc.lpszHostName = host; uc.dwHostNameLength = 256; uc.lpszUrlPath = path; uc.dwUrlPathLength = 4096;
    memset(&pg, 0, sizeof pg); pg.total = expect;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) { _snwprintf(why, 256, L"bad URL %.80ls", url); return 0; }
    if (!(ses = WinHttpOpen(L"wxrpkg/" WXR_PKG_VERSION, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0))) goto fail;
    WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &prot, sizeof prot);
    WinHttpSetTimeouts(ses, 30000, 30000, 60000, 120000);
    if (!(con = WinHttpConnect(ses, host, uc.nPort, 0))) goto fail;
    if (!(req = WinHttpOpenRequest(con, post ? L"POST" : L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0))) goto fail;
    if (ctype) { WCHAR h[200]; _snwprintf(h, 200, L"Content-Type: %ls", ctype); WinHttpAddRequestHeaders(req, h, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD); }
    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, post ? (void *)post : WINHTTP_NO_REQUEST_DATA, post ? (DWORD)strlen(post) : 0, post ? (DWORD)strlen(post) : 0, 0) || !WinHttpReceiveResponse(req, NULL)) goto fail;
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX);
    for (;;) {
        if (!WinHttpReadData(req, chunk, sizeof chunk, &n)) goto fail;
        if (!n) break;
        if (out) { if (!WriteFile(out, chunk, n, &w, NULL) || w != n) { _snwprintf(why, 256, L"cannot write the download (error %lu)", GetLastError()); goto done; }
                   pg.done += n; if (g_progress && GetTickCount() - pg.last > 250) { pg.last = GetTickCount(); printf("@bytes %llu %llu\n", pg.done, pg.total); fflush(stdout); } }
        else { if (len + n + 1 > cap) { cap = (len + n + 1) * 2; buf = (char *)realloc(buf, cap); if (!buf) { _snwprintf(why, 256, L"out of memory"); goto done; } } memcpy(buf + len, chunk, n); len += n; }
    }
    if (status != 200) { _snwprintf(why, 256, L"%ls answered HTTP %lu%hs%.120hs", host, status, buf && len ? ": " : "", buf && len ? (buf[len] = 0, buf) : ""); goto done; }
    if (out && g_progress) { printf("@bytes %llu %llu\n", pg.done, pg.total); fflush(stdout); }
    if (out && expect && pg.done != expect) { _snwprintf(why, 256, L"download is %llu bytes, expected %llu", pg.done, expect); goto done; }
    if (body) { if (!buf) buf = (char *)calloc(1, 1); else buf[len] = 0; *body = buf; buf = NULL; if (blen) *blen = len; }
    ok = 1; goto done;
fail:
    _snwprintf(why, 256, L"no connection to %ls (WinHTTP error %lu)", host, GetLastError());
done:
    free(buf); if (req) WinHttpCloseHandle(req); if (con) WinHttpCloseHandle(con); if (ses) WinHttpCloseHandle(ses);
    return ok;
}

/* ---- small text helpers (the answers are searched as text: JSON for one value, XML whose inner XML arrives entity-encoded) ---- */
static void st_unescape(char *s) {   /* &lt; &gt; &quot; &apos; &amp; in place */
    char *d = s;
    while (*s) {
        if (*s == '&') {
            if (!strncmp(s, "&lt;", 4)) { *d++ = '<'; s += 4; continue; }   if (!strncmp(s, "&gt;", 4)) { *d++ = '>'; s += 4; continue; }
            if (!strncmp(s, "&quot;", 6)) { *d++ = '"'; s += 6; continue; } if (!strncmp(s, "&apos;", 6)) { *d++ = '\''; s += 6; continue; }
            if (!strncmp(s, "&amp;", 5)) { *d++ = '&'; s += 5; continue; }
        }
        *d++ = *s++;
    }
    *d = 0;
}
/* value of key="..." / "key":"..." starting at p and before end; 0 if absent */
static int st_val(const char *p, const char *end, const char *key, char *out, size_t cap) {
    size_t kl = strlen(key); const char *q = p, *e;
    out[0] = 0;
    while ((q = strstr(q, key)) && (!end || q < end)) {
        const char *v = q + kl;
        if (*v == '"') v++;                 /* JSON: "key":"value" was searched as  key":"  */
        e = strchr(v, '"');
        if (e && (!end || e <= end) && (size_t)(e - v) < cap) { memcpy(out, v, e - v); out[e - v] = 0; return 1; }
        q += kl;
    }
    return 0;
}
static int st_between(const char *p, const char *a, const char *b, char *out, size_t cap) {
    const char *s = strstr(p, a), *e; out[0] = 0; if (!s) return 0; s += strlen(a); e = strstr(s, b);
    if (!e || (size_t)(e - s) >= cap) return 0; memcpy(out, s, e - s); out[e - s] = 0; return 1;
}
static char *st_read_file(const WCHAR *path) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); DWORD sz, rd = 0; char *b;
    if (h == INVALID_HANDLE_VALUE) return NULL; sz = GetFileSize(h, NULL); b = (char *)malloc(sz + 1);
    if (b) { ReadFile(h, b, sz, &rd, NULL); b[rd] = 0; } CloseHandle(h); return b;
}
/* replaces the first "{n}" */
static char *st_subst(char *tpl, const char *mark, const char *val) {
    char *p = strstr(tpl, mark), *r; size_t a, vl = strlen(val);
    if (!p) return tpl; a = p - tpl; r = (char *)malloc(strlen(tpl) + vl + 1);
    memcpy(r, tpl, a); memcpy(r + a, val, vl); strcpy(r + a + vl, p + strlen(mark)); free(tpl); return r;
}
static void st_now(char *created, char *expires) {   /* 2017-08-05T02:03:05.038Z */
    SYSTEMTIME t; FILETIME f; ULARGE_INTEGER u;
    GetSystemTime(&t); sprintf(created, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    SystemTimeToFileTime(&t, &f); u.LowPart = f.dwLowDateTime; u.HighPart = f.dwHighDateTime; u.QuadPart += 5ULL * 60 * 10000000; f.dwLowDateTime = u.LowPart; f.dwHighDateTime = u.HighPart;
    FileTimeToSystemTime(&f, &t); sprintf(expires, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
}
#define ST_TICKET "<User />"   /* anonymous fallback: no account, no device */
#define ST_TPL_OS "10.0.16184.1001"   /* the OS version inside the captured requests */
static char g_st_ticket[9200] = ST_TICKET;   /* the WindowsUpdateTicketsToken <User> content: anonymous, or the account's own ticket (st_load_user_ticket) */
static const char ST_HEAD[] =
    "<s:Envelope xmlns:a=\"http://www.w3.org/2005/08/addressing\" xmlns:s=\"http://www.w3.org/2003/05/soap-envelope\"><s:Header>"
    "<a:Action s:mustUnderstand=\"1\">http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService/%s</a:Action>"
    "<a:MessageID>urn:uuid:%s</a:MessageID><a:To s:mustUnderstand=\"1\">https://fe3.delivery.mp.microsoft.com/ClientWebService/client.asmx%s</a:To>"
    "<o:Security s:mustUnderstand=\"1\" xmlns:o=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd\">"
    "<Timestamp xmlns=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\"><Created>%s</Created><Expires>%s</Expires></Timestamp>"
    "<wuws:WindowsUpdateTicketsToken wsu:id=\"ClientMSA\" xmlns:wsu=\"http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd\" "
    "xmlns:wuws=\"http://schemas.microsoft.com/msus/2014/10/WindowsUpdateAuthorization\"><TicketType Name=\"MSA\" Version=\"1.0\" Policy=\"MBI_SSL\">%s</TicketType>"
    "</wuws:WindowsUpdateTicketsToken></o:Security></s:Header><s:Body>";
static void st_uuid(char *out) { GUID g; CoCreateGuid(&g); sprintf(out, "%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", g.Data1, g.Data2, g.Data3, g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]); }
static char *st_envelope(const char *action, const char *to_suffix, const char *body) {
    char created[40], expires[40], id[40], *r = (char *)malloc(sizeof ST_HEAD + strlen(body) + strlen(g_st_ticket) + 400);
    st_now(created, expires); st_uuid(id);
    sprintf(r, ST_HEAD, action, id, to_suffix, created, expires, g_st_ticket); strcat(r, body); strcat(r, "</s:Body></s:Envelope>"); return r;
}

/* ---- authenticated lookup: the account's own user ticket (optional) --------------------------------------------
 * When the signed-in account's USER ticket (service www.microsoft.com / policy MBI_SSL) is present, send it in the
 * WindowsUpdateTicketsToken so the delivery service returns packages the account is ENTITLED to - owned apps and
 * games that are not anonymously downloadable. The ticket is minted and cached by the layer (rt_msa.c) in the
 * user.ini seam; the installer only READS it here (DPAPI, current user) and never speaks the login protocol.
 * Absent or expired -> stays anonymous (<User />). The ticket is never logged (only its length) and only ever
 * leaves for the Microsoft delivery endpoint it authenticates to, exactly as the Windows Store client sends it. */
static void *st_unprotect_hex(const WCHAR *hex, DWORD *n) {
    DATA_BLOB in, out; DWORD len = (DWORD)lstrlenW(hex) / 2, i; BYTE *b, *r = NULL; unsigned v; *n = 0;
    if (!len || !(b = (BYTE *)malloc(len))) return NULL;
    for (i = 0; i < len; i++) { WCHAR t[3] = { hex[i * 2], hex[i * 2 + 1], 0 }; swscanf(t, L"%x", &v); b[i] = (BYTE)v; }
    in.pbData = b; in.cbData = len;
    if (CryptUnprotectData(&in, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        if ((r = (BYTE *)malloc(out.cbData + 1))) { memcpy(r, out.pbData, out.cbData); r[out.cbData] = 0; *n = out.cbData; }
        LocalFree(out.pbData); }
    free(b); return r;
}
static void st_load_user_ticket(void) {
    WCHAR ini[MAX_PATH], val[9200], *comma; FILETIME ft; ULONGLONG now, exp; DWORD n = 0; char *t;
    lstrcpyA(g_st_ticket, ST_TICKET);
    _snwprintf(ini, MAX_PATH, L"%ls\\ProgramData\\Identity\\user.ini", g_root);
    if (!GetPrivateProfileStringW(L"userticketcache", L"www.microsoft.com|mbi_ssl", L"", val, 9200, ini) || !(comma = wcschr(val, L','))) return;
    *comma = 0; exp = _wcstoui64(val, NULL, 16);
    GetSystemTimeAsFileTime(&ft); now = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    if (exp && exp <= now) { dbg(L"store: the account's cached ticket has expired - anonymous lookup"); return; }
    t = (char *)st_unprotect_hex(comma + 1, &n);
    if (t && t[0] && strlen(t) < sizeof g_st_ticket - 20) { sprintf(g_st_ticket, "<User>%s</User>", t); dbg(L"store: authenticated lookup with the account ticket (%d chars)", (int)strlen(t)); }
    if (t) { SecureZeroMemory(t, n ? n : (DWORD)strlen(t)); free(t); }
}

/* ---- the product's packages ---- */
/* rank: the service's PackageRank - higher = the newer release of the product.
 * Note that the rank is NOT chronological: a product's history is a sequence of releases, and
 * the rank numbers them in the order the Store published them.  A 2018 build can therefore have
 * a higher rank than a 2019 one (Media Player: 2019.22031.x is the old Groove Music, 11.2609.x
 * the current app; rank 30153 against 3xxxx+).  The rank is what decides which release the
 * Store would install, so it is the right order to walk when looking for a build this
 * environment can run. */
typedef struct {
    WCHAR moniker[400], name[256], arch[16];
    ULONGLONG ver;
    char update[40], rev[12], digest[64];
    WCHAR file[128];
    ULONGLONG size;
    int encrypted, bundle;
    long rank;
    /* The Windows this package needs, as the service says it.  It is NOT AppMinVersion (the
     * service does not send that attribute at all - verified against the live service: 0
     * occurrences in a 370 KB answer); it is the package own TargetMinVersion, inside the
     * ApplicabilityBlob, packed as a 64-bit version (10.0.19041.0 -> 2814751014977536). */
    ULONGLONG minver;
} StEnt;
typedef struct { StEnt *e; int n; WCHAR title[200], family[300], product[32]; } StList;
static void st_split(StEnt *e) {   /* Name_Version_Arch_ResourceId_PublisherId */
    WCHAR t[400], *p1, *p2, *p3; lstrcpynW(t, e->moniker, 400);
    if ((p1 = wcschr(t, '_')) && (p2 = wcschr(p1 + 1, '_')) && (p3 = wcschr(p2 + 1, '_'))) { *p1 = *p2 = *p3 = 0; lstrcpynW(e->name, t, 256); parse_ver(p1 + 1, &e->ver); lstrcpynW(e->arch, p2 + 1, 16); }
}
static int st_list(const WCHAR *what, StList *L, WCHAR *why) {
    WCHAR url[1024], tplpath[MAX_PATH], exe[MAX_PATH], *sl; char *cat = NULL, *ck = NULL, *req = NULL, *sync = NULL, *tpl = NULL, *p, wu[64], fam[300], title[400], pid[64], cookie[2048], created[40], expires[40]; int cap = 0, i;
    memset(L, 0, sizeof *L); st_state("lookup"); st_load_user_ticket();
    if (wcschr(what, '_')) _snwprintf(url, 1024, L"https://displaycatalog.mp.microsoft.com/v7.0/products/lookup?alternateId=PackageFamilyName&Value=%ls&market=US&languages=en-US,neutral&fieldsTemplate=InstallAgent", what);   /* without the template the lookup leaves the fulfilment data out */
    else _snwprintf(url, 1024, L"https://displaycatalog.mp.microsoft.com/v7.0/products/%ls?market=US&languages=en-US,neutral", what);
    if (!st_http(url, NULL, NULL, &cat, NULL, NULL, 0, why)) return 0;
    if (!st_val(cat, NULL, "\"WuCategoryId\":", wu, sizeof wu) || !wu[0]) { _snwprintf(why, 256, L"the Store catalogue has no downloadable package for %ls (not an app, or not found)", what); free(cat); return 0; }
    st_val(cat, NULL, "\"PackageFamilyName\":", fam, sizeof fam); st_val(cat, NULL, "\"ProductTitle\":", title, sizeof title); st_val(cat, NULL, "\"ProductId\":", pid, sizeof pid); free(cat);
    MultiByteToWideChar(CP_UTF8, 0, fam, -1, L->family, 300); MultiByteToWideChar(CP_UTF8, 0, title, -1, L->title, 200); MultiByteToWideChar(CP_UTF8, 0, pid, -1, L->product, 32);
    dbg(L"store: %ls = \"%ls\", family %ls, category %hs", what, L->title, L->family, wu);
    /* cookie */
    st_now(created, expires);
    { char body[600]; sprintf(body, "<GetCookie xmlns=\"http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService\"><oldCookie></oldCookie><lastChange>2015-10-21T17:01:07.1472913Z</lastChange><currentTime>%s</currentTime><protocolVersion>1.40</protocolVersion></GetCookie>", created);
      req = st_envelope("GetCookie", "", body); }
    if (!st_http(FE3_URL, req, L"application/soap+xml; charset=utf-8", &ck, NULL, NULL, 0, why)) { free(req); return 0; }
    free(req); req = NULL;
    if (!st_between(ck, "<EncryptedData>", "</EncryptedData>", cookie, sizeof cookie)) { _snwprintf(why, 256, L"the delivery service gave no cookie"); free(ck); return 0; }
    free(ck);
    /* sync */
    GetModuleFileNameW(NULL, exe, MAX_PATH); if ((sl = wcsrchr(exe, '\\'))) *sl = 0;
    _snwprintf(tplpath, MAX_PATH, L"%ls\\data\\wu_sync_request.xml", exe);
    if (!(tpl = st_read_file(tplpath))) { _snwprintf(why, 256, L"%ls is missing (part of the layer)", tplpath); return 0; }
    if (!strncmp(tpl, "\xEF\xBB\xBF", 3)) memmove(tpl, tpl + 3, strlen(tpl + 3) + 1);
    tpl = st_subst(tpl, "{0}", cookie); tpl = st_subst(tpl, "{1}", wu); tpl = st_subst(tpl, "{2}", g_st_ticket);
    /* the captured request says Windows 10.0.16184: the service then offers only packages that old build can run (Media Player
       stopped at 10.22031). Say what this environment provides instead. */
    { char osv[40]; WideCharToMultiByte(CP_UTF8, 0, g_osver, -1, osv, sizeof osv, NULL, NULL); while (strstr(tpl, ST_TPL_OS)) tpl = st_subst(tpl, ST_TPL_OS, osv); }
    st_state("sync");
    if (!st_http(FE3_URL, tpl, L"application/soap+xml; charset=utf-8", &sync, NULL, NULL, 0, why)) { free(tpl); return 0; }
    free(tpl); st_unescape(sync);
    for (p = sync; (p = strstr(p, "<UpdateInfo>")); ) {
        char *end = strstr(p, "</UpdateInfo>"), id[24], mon[400], tag[80], *x, *u; StEnt *e;
        if (!end) break;
        x = strstr(p, "<SecuredFragment>");
        if (x && x < end && st_between(p, "<ID>", "</ID>", id, sizeof id) && st_val(p, end, "PackageMoniker=", mon, sizeof mon) && (x = strstr(p, "<Xml><UpdateIdentity ")) && x < end) {
            if (L->n == cap) { cap = cap ? cap * 2 : 64; L->e = (StEnt *)realloc(L->e, cap * sizeof(StEnt)); }
            e = &L->e[L->n]; memset(e, 0, sizeof *e);
            MultiByteToWideChar(CP_UTF8, 0, mon, -1, e->moniker, 400); st_split(e);
            st_val(x, end, "UpdateID=", e->update, sizeof e->update); st_val(x, end, "RevisionNumber=", e->rev, sizeof e->rev);
            /* PackageRank lives in the <Properties ... PackageRank="N"> element, NOT in
               <UpdateIdentity> (which only carries UpdateID and RevisionNumber).  The search
               must not match "ApplyPackageRank=", which the service also sends: st_val() looks
               for a plain substring, so the key is searched with its leading quote (the plain
               "PackageRank=" would match ApplyPackageRank="true" and the rank would be 0). */
            { char rk[16]; if (st_val(x, end, "PackageRank=\"", rk, sizeof rk)) e->rank = atol(rk); }
            /* the Windows this package needs.  The service sends it twice and NOT as AppMinVersion
               (which it does not send at all - verified against the live service: 0 occurrences in
               a 370 KB answer).  It is inside the ApplicabilityBlob, as the packed 64-bit
               version of the package own TargetMinVersion:
                   "content.targetPlatforms":[{"platform.maxVersionTested":N,"platform.minVersion":N,...}]
               10.0.19041.0 comes as 2814751014977536 = (10<<48)|(0<<32)|(19041<<16)|0.
               The old AppMinVersion attribute is still read as a fallback, for an answer that
               carries it. */
            { char mv[40]; WCHAR wmv[40]; ULONGLONG v;
              if (st_val(x, end, "platform.minVersion\":", mv, sizeof mv) && (v = _strtoui64(mv, NULL, 10)) != 0)
                  e->minver = ((v >> 48) << 48) | (((v >> 32) & 0xFFFF) << 32) | (((v >> 16) & 0xFFFF) << 16) | (v & 0xFFFF);
              else if (st_val(x, end, "AppMinVersion=\"", mv, sizeof mv) && MultiByteToWideChar(CP_UTF8, 0, mv, -1, wmv, 40) > 0) parse_ver(wmv, &e->minver); }
            /* its file: <Update><ID>id</ID> ... <File FileName= Digest= Size= > (the Abm_*.cab beside it is the block map) */
            sprintf(tag, "<Update><ID>%s</ID>", id);
            if ((u = strstr(sync, tag))) { char *ue = strstr(u, "</Update>"), *f = u, fn[128], sz[24];
                while (ue && (f = strstr(f, "<File ")) && f < ue) { char *fe = strchr(f, '>');
                    if (fe && st_val(f, fe, "FileName=", fn, sizeof fn) && _strnicmp(fn, "Abm_", 4)) {
                        const char *ext = strrchr(fn, '.');
                        MultiByteToWideChar(CP_UTF8, 0, fn, -1, e->file, 128); st_val(f, fe, "Digest=", e->digest, sizeof e->digest);
                        if (st_val(f, fe, "Size=", sz, sizeof sz)) e->size = _strtoui64(sz, NULL, 10);
                        e->encrypted = ext && (ext[1] == 'e' || ext[1] == 'E'); e->bundle = ext && strstr(ext, "bundle") != NULL; break; }
                    f += 6; } }
            if (e->file[0] && e->update[0]) L->n++;
        }
        p = end;
    }
    free(sync);
    for (i = 0; i < L->n; i++) dbg(L"store:   %ls  rank %ld  %ls  %llu bytes%ls", L->e[i].moniker, L->e[i].rank, L->e[i].file, L->e[i].size, L->e[i].encrypted ? L" (encrypted)" : L"");
    if (!L->n) { _snwprintf(why, 256, L"the delivery service lists no package for \"%ls\"", L->title); return 0; }
    return 1;
}
/* downloads entry e into dir; path of the file in out */
static int st_fetch(const StEnt *e, const WCHAR *dir, WCHAR *out, WCHAR *why) {
    char body[1800], *req, *resp = NULL, *p, url[2048] = ""; WCHAR wurl[2048]; HANDLE h; int ok;
    sprintf(body, "<GetExtendedUpdateInfo2 xmlns=\"http://www.microsoft.com/SoftwareDistribution/Server/ClientWebService\"><updateIDs><UpdateIdentity><UpdateID>%s</UpdateID><RevisionNumber>%s</RevisionNumber></UpdateIdentity></updateIDs>"
                  "<infoTypes><XmlUpdateFragmentType>FileUrl</XmlUpdateFragmentType><XmlUpdateFragmentType>FileDecryption</XmlUpdateFragmentType></infoTypes>"
                  "<deviceAttributes>BranchReadinessLevel=CB;CurrentBranch=rs_prerelease;OEMModel=Virtual Machine;FlightRing=WIS;AttrDataVer=21;SystemManufacturer=Microsoft Corporation;InstallLanguage=en-US;OSUILocale=en-US;InstallationType=Client;FlightingBranchName=external;FirmwareVersion=Hyper-V UEFI Release v2.5;SystemProductName=Virtual Machine;OSSkuId=48;FlightContent=Branch;App=WU;OEMName_Uncleaned=Microsoft Corporation;AppVer=10.0.16184.1001;OSArchitecture=AMD64;SystemSKU=None;UpdateManagementGroup=2;IsFlightingEnabled=1;IsDeviceRetailDemo=0;TelemetryLevel=3;OSVersion=10.0.16184.1001;DeviceFamily=Windows.Desktop;</deviceAttributes></GetExtendedUpdateInfo2>", e->update, e->rev);
    { char osv[40], *b2 = _strdup(body); WideCharToMultiByte(CP_UTF8, 0, g_osver, -1, osv, sizeof osv, NULL, NULL); while (strstr(b2, ST_TPL_OS)) b2 = st_subst(b2, ST_TPL_OS, osv);
      req = st_envelope("GetExtendedUpdateInfo2", "/secured", b2); free(b2); }
    ok = st_http(FE3_URL L"/secured", req, L"application/soap+xml; charset=utf-8", &resp, NULL, NULL, 0, why); free(req);
    if (!ok) return 0;
    for (p = resp; (p = strstr(p, "<FileLocation>")); p += 14) { char dg[64], *end = strstr(p, "</FileLocation>");
        if (end && st_between(p, "<FileDigest>", "</FileDigest>", dg, sizeof dg) && !strcmp(dg, e->digest) && st_between(p, "<Url>", "</Url>", url, sizeof url)) break; url[0] = 0; }
    if (!url[0]) dbg(L"store: no FileLocation with digest %hs for update %hs rev %hs in: %.1500hs", e->digest, e->update, e->rev, resp);
    free(resp);
    if (!url[0]) { _snwprintf(why, 256, L"the delivery service gave no download address for %ls", e->moniker); return 0; }
    st_unescape(url); MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 2048);
    _snwprintf(out, MAX_PATH, L"%ls\\%ls", dir, e->file);
    if ((h = CreateFileW(out, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)) == INVALID_HANDLE_VALUE) { _snwprintf(why, 256, L"cannot create %ls (error %lu)", out, GetLastError()); return 0; }
    info(L"Downloading %ls (%.1f MB)", e->moniker, e->size / 1048576.0);
    ok = st_http(wurl, NULL, NULL, NULL, NULL, h, e->size, why); CloseHandle(h);
    if (!ok) DeleteFileW(out);
    return ok;
}
/* ================= compatibility with the environment =================
 * st_xaml_ceiling() and st_xaml_major() live in wxrpkg.c (they are shared with "wxrpkg check").
 *
 * A Store package is only usable if the XAML framework it needs is one the layer emulates
 * (see the long comment about the 2.6 / 2.7 / 2.8 ceiling in wxrpkg.c).  A package that declares
 * a Windows.* TargetDeviceFamily above the image is refused later, by cmd_add(), which already
 * checks the manifest's os_min against g_osver.
 *
 * There are two different questions here, and both have to be answered before anything is
 * downloaded:
 *
 *   1. Does the package target a Windows newer than the image?  The service says so in the
 *      ApplicabilityBlob, as the package own TargetMinVersion (packed as a 64-bit version),
 *      which st_list() reads into StEnt::minver.  This is the "the app was built for a newer
 *      Windows than this image" case.
 *   2. Does the package need a XAML framework newer than the layer emulates?  For a framework
 *      package the answer is in its own name (Microsoft.UI.Xaml.2.8 -> 8).  For an APP package
 *      the answer is in its manifest, which is only readable after downloading it - so the
 *      selection walks the candidates newest first and checks each one own manifest, with a
 *      pre-filter (st_release_too_new) that skips the releases which are obviously too new
 *      WITHOUT downloading them.
 *
 * The second check is why "wxrpkg store" cannot simply take the newest release: on a 19041
 * image the newest Calculator needs Microsoft.UI.Xaml 2.8 (Windows 11) and dies during its own
 * start-up.  The Store still offers every older release, and the right one has to be picked. */

/* ================= which XAML family does a release of an app need? =================
 *
 * The delivery service does NOT tell which framework a package needs: the SyncUpdates answer
 * carries only the moniker, the rank and the file (checked against the live service - there is
 * no AppMinVersion, no TargetDeviceFamily and no framework field).  The dependency is only
 * visible inside the package own AppxManifest.xml, which means the ONLY way to know for sure is
 * to download the package and read it - 20 MB per candidate.
 *
 * But the Store offers EVERY historical release of a product, and for a given product the
 * releases are ordered: the newer the release, the newer the framework it was built against.
 * The release own version number says which era it belongs to, and the eras are documented:
 *
 *     Microsoft.UI.Xaml 2.2   (2020)     -> the Windows 10 2004 era
 *     Microsoft.UI.Xaml 2.4   (2021)     -> the Windows 10 2004/20H2 era
 *     Microsoft.UI.Xaml 2.6   (June 2021)-> the last of the 19041 era
 *     Microsoft.UI.Xaml 2.7   (Sept 2021)-> the 21H2 era
 *     Microsoft.UI.Xaml 2.8   (July 2022)-> the Windows 11 era
 *
 * A release built after the environment own image was cut therefore needs a framework the
 * environment cannot provide, and it can be skipped WITHOUT downloading it.  That turns the
 * "download every candidate until one works" walk into "download one candidate".
 *
 * This is only a PRE-FILTER.  The authority is still the package own manifest, which
 * st_resolve_deps() reads after the download: if the manifest turns out to be fine the package
 * is installed, and if not the next-older release is tried.  The pre-filter only ever skips a
 * release the manifest check would have rejected anyway, so it can never install something the
 * environment cannot run - and it never rejects a release that would have worked.
 *
 * The mapping is by the release own version, and it comes from the manifests that were read
 * back from the real packages (Calculator, 9wzdncrfhvn5, the full release history):
 *
 *      2021.2210 .. 2021.2607   -> Microsoft.UI.Xaml 2.8   (the Windows 11 era)
 *      2020.1910, 2020.2103     -> Microsoft.UI.Xaml 2.8   (still the 2.8 generation)
 *      2019.603 and older       -> Microsoft.UI.Xaml 2.2   (the 19041 era)
 *
 * The Store does not offer Microsoft.UI.Xaml 2.6 or 2.7, so for this layer the only two
 * generations that matter are 2.2 (the 19041 image) and 2.8 (the Windows 11 image).  The
 * mapping is therefore expressed against the era boundary that the manifests show:
 *
 *      a release whose version is 2020.1900 or newer  -> the 2.8 generation
 *      a release whose version is older              -> the 2.2 generation
 *
 * compared against the environment own ceiling (st_xaml_ceiling()).  A version that is not a
 * date-like one (Media Player 11.2609.x, the old Groove Music 2019.22031.x) is not guessed
 * about at all: it is left to the manifest check. */
static unsigned st_xaml_for_release(ULONGLONG ver) {
    unsigned major = (unsigned)(ver >> 48), minor = (unsigned)((ver >> 32) & 0xFFFF);
    /* the date-like versions are "<year>.<build>", with the build as four digits (2021.2607,
       2020.2103, 2019.603).  Anything else is not a release this rule can speak about. */
    if (major != 2020 && major != 2021) return 0;       /* not date-like: do not guess */
    if (major == 2021) return 8;                       /* every 2021 release needs the 2.8 generation */
    if (minor >= 1900) return 8;                       /* 2020.19xx and newer: the 2.8 generation */
    return 2;                                          /* 2020.18xx and older: the 2.2 generation */
}

/* Would this release of an app need a XAML framework the environment cannot provide?
 *
 * Only for the packages whose version is date-like (2020.xxxx, 2021.xxxx): an app whose version
 * is not (Media Player 11.2609.x, the old Groove Music 2019.22031.x) is left to the manifest
 * check alone, because guessing for those would be wrong.  A framework package is not an app and
 * is handled by st_compat_ok(), which reads the version out of its own name. */
static int st_release_too_new(const StEnt *e, WCHAR *why) {
    unsigned need = st_xaml_for_release(e->ver), ceil = st_xaml_ceiling();
    if (!need) return 0;                               /* the version is not date-like: do not guess */
    if (need <= ceil) return 0;                        /* the framework this release needs exists here */
    _snwprintf(why, 256, L"it is a %ls release and needs Microsoft.UI.Xaml %u, but this environment (Windows %ls) only provides Microsoft.UI.Xaml %u",
               e->moniker, need, g_osver, ceil);
    return 1;
}
/* Does the package target a Windows newer than the image?  (the service's own view) */
static int st_os_ok(const StEnt *e, WCHAR *why) {
    ULONGLONG osv = 0;
    if (!e->minver) return 1;                       /* the service did not say */
    if (!parse_ver(g_osver, &osv)) return 1;
    if (e->minver <= osv) return 1;
    _snwprintf(why, 256, L"it needs a newer Windows than this environment, which is Windows %ls", g_osver);
    return 0;
}

/* Is this Store package something the environment can actually run?  (the framework case) */
static int st_compat_ok(const StEnt *e, WCHAR *why) {
    int maj = st_xaml_major(e->moniker), ceil = (int)st_xaml_ceiling();
    if (maj > ceil) {
        _snwprintf(why, 256, L"it needs Microsoft.UI.Xaml %d, but this environment (Windows %ls) only provides Microsoft.UI.Xaml %d",
                   maj, g_osver, ceil);
        return 0;
    }
    return 1;
}

/* The candidates for `name`, newest first.
   Newest = highest PackageRank, then highest version: bundle version numbers are NOT comparable
   across a product's history (Media Player: 2019.22031.x is the old Groove Music, 11.2609.x the
   current app; rank 30153 against 3xxxx+).
   The list is what cmd_store() walks when the newest release turns out to be incompatible: the
   Store keeps offering every historical release, and the right one for this environment is
   usually a few ranks down.
   `skip_os` drops the packages the service says need a newer Windows than the image. */
#define ST_MAXCAND 64
/* The candidates for a product, newest first.
   `era[i]` is 0 when the candidate may be tried, or 1 when it is already known to need a XAML
   framework this environment cannot provide (see st_release_too_new).  Such a candidate is kept
   in the list - so that the caller can report why it was skipped - but it is never downloaded. */
typedef struct { const StEnt *e[ST_MAXCAND]; WCHAR why[ST_MAXCAND][256]; int era[ST_MAXCAND]; int n; } StCands;

static void st_cands(const StList *L, const WCHAR *name, ULONGLONG minver, int skip_os, StCands *C) {
    int i, j;
    C->n = 0;
    for (i = 0; i < L->n; i++) { const StEnt *e = &L->e[i];
        if (_wcsicmp(e->name, name) || e->encrypted || !arch_ok(e->arch) || e->ver < minver) continue;
        if (skip_os) { WCHAR why[256]; if (!st_os_ok(e, why)) { dbg(L"store: %ls is not for this Windows: %ls", e->moniker, why); continue; } }
        C->why[C->n][0] = 0; C->era[C->n] = 0;
        if (st_release_too_new(e, C->why[C->n])) C->era[C->n] = 1;
        C->e[C->n++] = e; }
    /* sort by rank (descending), then by version (descending) - a simple insertion sort, the
       lists are short and this keeps the order stable.  The per-candidate "why" and "era"
       travel with the entry. */
    for (i = 1; i < C->n; i++) { const StEnt *k = C->e[i]; WCHAR kw[256]; int ke = C->era[i];
        lstrcpynW(kw, C->why[i], 256);
        for (j = i - 1; j >= 0; j--) { const StEnt *o = C->e[j];
            if (o->rank > k->rank || (o->rank == k->rank && o->ver >= k->ver)) break;
            C->e[j + 1] = C->e[j]; lstrcpynW(C->why[j + 1], C->why[j], 256); C->era[j + 1] = C->era[j]; }
        C->e[j + 1] = k; lstrcpynW(C->why[j + 1], kw, 256); C->era[j + 1] = ke; }
}

/* newest unencrypted entry called `name` that x64 can use (bundles are "neutral"); minver 0 = any.
   Only packages the environment can actually run are considered (st_os_ok + st_compat_ok). */
static const StEnt *st_pick(const StList *L, const WCHAR *name, ULONGLONG minver) {
    StCands C; int i; const StEnt *best = NULL;
    st_cands(L, name, minver, 1, &C);
    for (i = 0; i < C.n; i++) { const StEnt *e = C.e[i]; WCHAR why[256];
        if (!st_compat_ok(e, why)) { dbg(L"store: %ls", why); continue; }
        best = e; break; }
    return best;
}
/* the newest entry of `name` ignoring the compatibility ceiling: only used to explain WHY
 * nothing compatible was found ("the Store offers 11.2607 but it needs Microsoft.UI.Xaml 8"). */
static const StEnt *st_pick_any(const StList *L, const WCHAR *name, ULONGLONG minver) {
    StCands C; int i; const StEnt *best = NULL;
    st_cands(L, name, minver, 0, &C);
    for (i = 0; i < C.n; i++) { best = C.e[i]; break; }
    return best;
}

static int cmd_add(WCHAR **paths, int npaths, WCHAR **dpaths, int ndpaths, int force_update, int any_os);
/* is this exact Store package what the user already has? (bundles: the record's Bundle field; plain packages: the record itself) */
static int st_have(const StEnt *m) {
    WCHAR *l = user_list(g_user), *s; int r = 0;
    for (s = l; *s && !r; s += wcslen(s) + 1) { WCHAR bn[400]; rec_get(s, L"Bundle", bn, 400); if (!_wcsicmp(bn, m->moniker) || !_wcsicmp(s, m->moniker)) r = 1; }
    free(l); return r;
}
/* after an install: start menu entries, icons and display names (wxr sync, beside this exe in the layer) */
static void st_shell_sync(void) {
    static int done; WCHAR exe[MAX_PATH], cmd[MAX_PATH + 16], *sl; STARTUPINFOW si; PROCESS_INFORMATION pi;
    if (done) return; done = 1;   /* once per run: wxrpkg store installs through cmd_add, which syncs already */
    GetModuleFileNameW(NULL, exe, MAX_PATH); if (!(sl = wcsrchr(exe, '\\'))) return; lstrcpyW(sl + 1, L"wxr.exe"); if (!exists(exe)) return;
    _snwprintf(cmd, MAX_PATH + 15, L"\"%ls\" sync", exe); memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (CreateProcessW(exe, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) { WaitForSingleObject(pi.hProcess, 60000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
/* ================= the dependency set of a downloaded package =================
 * The XAML framework an app needs is only visible in its own manifest, so it can only be known
 * after the package has been downloaded.  st_resolve_deps() reads the manifest and decides:
 *
 *   ok = 1  every dependency is either already installed, or the Store offers a release of it
 *           that this environment can run  -> the app can be installed
 *   ok = 0  a dependency cannot be satisfied here  -> the app cannot run
 *
 * The answer decides whether the candidate is kept or skipped in favour of an older release of
 * the same app.  That is the whole point: on a 19041 image the newest Calculator needs
 * Microsoft.UI.Xaml 2.8 (Windows 11 only), but the Store still offers the 2021 releases built
 * against 2.6, and those DO run. */
typedef struct {
	int ok;                     /* 1 = the app can run here, 0 = it cannot */
	WCHAR why[256];             /* the reason when it cannot */
	WCHAR needs[256];           /* the framework it needs, for the message */
	const StEnt *dep[16];       /* the framework packages to fetch */
	int ndep;
} StDeps;

/* the dependencies of the package in `mainfile`, and whether this environment can satisfy them */
static void st_resolve_deps(const WCHAR *mainfile, const WCHAR *tmp, const StList *L, StDeps *D) {
	Pkg *b; int nb = 0, i, j; WCHAR why[256];
	memset(D, 0, sizeof *D); D->ok = 1;
	b = (Pkg *)calloc(MAXB, sizeof(Pkg));
	if (!b) { D->ok = 0; lstrcpyW(D->why, L"out of memory"); return; }
	if (!load_input(mainfile, 0, 0, tmp, b, &nb, why)) {
		/* The package could not be read.  That is not a compatibility problem, so the reason is
		   kept for the caller to report as an error instead of silently skipping the candidate. */
		lstrcpynW(D->why, why, 256); D->ok = 0; free(b); return; }
	for (i = 0; i < nb; i++) for (j = 0; j < b[i].ndeps; j++) { const Dep *d = &b[i].deps[j];
		WCHAR have[400]; ULONGLONG mv = 0; const StEnt *fe; WCHAR why2[256] = L"";
		if (resolve_dep(d, NULL, 0, have)) continue;          /* already installed */
		parse_ver(d->minver, &mv);
		if ((fe = st_pick(L, d->name, mv))) {                   /* the Store has a usable one */
			if (D->ndep < 16) D->dep[D->ndep++] = fe;
			continue; }
		/* No usable release of this dependency: the app cannot run here. */
		{ const StEnt *any = st_pick_any(L, d->name, mv);
		  if (any) { st_compat_ok(any, why2);
			   _snwprintf(D->why, 256, L"it needs %ls %ls or newer, and the Store only offers %ls, which this environment cannot run (%ls)",
					   d->name, d->minver, any->moniker, why2[0] ? why2 : L"it targets a newer Windows"); }
		  else
			   _snwprintf(D->why, 256, L"it needs %ls %ls or newer, which this environment cannot provide",
					   d->name, d->minver); }
		lstrcpynW(D->needs, d->name, 256);
		D->ok = 0; free(b); return; }
	free(b);
}

/* wxrpkg store <ProductId | PackageFamilyName> [--download-only | --check]
   --progress also prints "@product <id>", "@family <name>", "@package <full name>", "@size <bytes>", "@update yes|no" (no = the user has it).

   The Store offers every historical release of a product, and the newest one is not always the
   one this environment can run: on a 19041 image the newest Calculator needs Microsoft.UI.Xaml
   2.8, which is Windows 11 only, and it aborts during its own start-up.  So the candidates are
   walked newest first and the first one whose dependencies this environment can satisfy is the
   one that gets installed - which is what the Store itself would have installed on a machine
   running that Windows. */
static int cmd_store(const WCHAR *what, int download_only, int force_update, int any_os) {
	StList L; WCHAR why[256] = L"", dir[MAX_PATH], depdir[MAX_PATH], tmp[MAX_PATH], mainfile[MAX_PATH], f[MAX_PATH], name[256], *us;
	const StEnt *m = NULL; StCands C; StDeps D; int rc = 1, nfw = 0, i, k, tried = 0, chosen = -1;
	WCHAR skipwhy[512] = L"";
	CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (!st_list(what, &L, why)) { err(L"%ls", why); st_state("failed"); return 1; }
	lstrcpynW(name, L.family, 256); if ((us = wcsrchr(name, '_'))) *us = 0;          /* family = Name_PublisherId */
	st_cands(&L, name, 0, 1, &C);
	if (!C.n) {
		/* Nothing this environment can run.  If the Store does offer the app but only in a
		   version that needs a newer Windows than the image, say exactly that -- otherwise the
		   user gets a cryptic "no package this environment can install" and no idea of what to
		   do. */
		const StEnt *any = st_pick_any(&L, name, 0);
		if (any) { WCHAR cw[256];
				   if (!st_compat_ok(any, cw)) { } else if (!st_release_too_new(any, cw)) cw[0] = 0;
				   if (cw[0]) {
					   err(L"%ls cannot be installed in this environment: %ls", L.title, cw);
					   err(L"  the Store only offers %ls, which needs a newer Windows than this environment provides",
						   any->moniker);
					   err(L"  install the app from the Windows 10 image own package instead, or use an older release of it");
					   if (g_lines) { lines_out(L"FAIL", L"the Store only offers a release that this environment cannot run"); lines_data(L"reason", cw); }
					   st_state("failed"); free(L.e); return 1; } }
		err(L"\"%ls\" has no package this environment can install (only encrypted or other-architecture packages are offered)", L.title);
		st_state("failed"); free(L.e); return 1; }
	_snwprintf(dir, MAX_PATH, L"%ls\\Temp\\store-%lu", g_root, GetCurrentProcessId()); _snwprintf(depdir, MAX_PATH, L"%ls\\deps", dir); _snwprintf(tmp, MAX_PATH, L"%ls\\x", dir);
	mkdirs(depdir); mkdirs(tmp);
	st_state("download");
	/* ---- walk the candidates, newest first ---- */
	for (k = 0; k < C.n; k++) {
		const StEnt *cand = C.e[k]; WCHAR dwhy[256], cw[256];
		if (!st_compat_ok(cand, cw)) {
			_snwprintf(skipwhy, 512, L"%ls: %ls", cand->moniker, cw);
			dbg(L"store: %ls", skipwhy); continue; }
		if (C.era[k]) {
			/* Already known to need a XAML framework this environment cannot provide, from the
			   release own version: do not download 20 MB to find that out. */
			_snwprintf(skipwhy, 512, L"%ls: %ls", cand->moniker, C.why[k]);
			dbg(L"store: %ls", skipwhy);
			if (k + 1 < C.n) {
				info(L"skipping %ls: %ls", cand->moniker, C.why[k]);
				if (g_lines) { lines_data(L"skipped", cand->moniker); lines_data(L"reason", C.why[k]); } }
			continue; }
		tried++;
		info(L"trying %ls", cand->moniker);
		if (!st_fetch(cand, dir, mainfile, dwhy)) {
			/* A download that fails is not a compatibility problem: report it and stop. */
			err(L"%ls", dwhy); goto out; }
		st_resolve_deps(mainfile, tmp, &L, &D);
		if (!D.ok && D.why[0] && !wcscmp(D.why, L"out of memory")) { err(L"out of memory"); goto out; }
		if (!D.ok) {
			/* This release cannot run here: say why and try the next-older release of the app. */
			if (k + 1 < C.n) {
				info(L"  %ls cannot run here: %ls", cand->moniker, D.why);
				info(L"  looking for an older release of %ls that this environment can run", L.title);
				if (g_lines) { lines_data(L"skipped", cand->moniker); lines_data(L"reason", D.why); }
				DeleteFileW(mainfile);
				_snwprintf(skipwhy, 512, L"%ls: %ls", cand->moniker, D.why);
				continue; }
			/* It was the last candidate: this is a real refusal. */
			err(L"%ls cannot be installed in this environment: %ls", cand->moniker, D.why);
			err(L"  the Store does not offer an older release of %ls that this environment can run", L.title);
			if (g_lines) { lines_out(L"FAIL", L"no release of this app can run in this environment");
						   lines_data(L"reason", D.why); if (D.needs[0]) lines_data(L"needs", D.needs); }
			goto out; }
		m = cand; chosen = k; break; }
	if (!m) {
		if (tried) {
			err(L"%ls cannot be installed in this environment", L.title);
			err(L"  %ls", skipwhy[0] ? skipwhy : L"no release of it can run here");
			if (g_lines) { lines_out(L"FAIL", L"no release of this app can run in this environment");
						   lines_data(L"reason", skipwhy[0] ? skipwhy : L"no release of it can run here"); } }
		goto out; }
	if (chosen > 0) {
		info(L"%ls: %ls", L.title, m->moniker);
		info(L"  (the newest release, %ls, needs a newer Windows than this environment provides)", C.e[0]->moniker);
		if (g_lines) lines_data(L"fallback", m->moniker);
	} else
		info(L"%ls: %ls", L.title, m->moniker);
	{ int have = st_have(m);
	  if (g_progress) { printf("@product %ls\n@family %ls\n@package %ls\n@size %llu\n@update %s\n", L.product, L.family, m->moniker, m->size, have ? "no" : "yes"); fflush(stdout); }
	  if (g_lines) { WCHAR sz[32]; _snwprintf(sz, 32, L"%llu", m->size);
					 lines_data(L"product", L.product); lines_data(L"family", L.family); lines_data(L"package", m->moniker);
					 lines_data(L"size", sz); lines_data(L"update", have ? L"no" : L"yes"); }
	  if (have && !force_update) { info(L"%ls is installed and up to date", L.title); st_state("done"); free(L.e); return 0; }
	  if (download_only == 2) { info(L"%ls can be installed or updated", L.title); st_state("done"); free(L.e); return 0; } }   /* --check */
	/* the framework packages st_resolve_deps() found */
	for (i = 0; i < D.ndep; i++) {
		_snwprintf(f, MAX_PATH, L"%ls\\%ls", depdir, D.dep[i]->file); if (exists(f)) continue;
		if (!st_fetch(D.dep[i], depdir, f, why)) { err(L"%ls", why); goto out; } nfw++; }
	if (download_only) { info(L"Downloaded to %ls", dir); st_state("done"); free(L.e); return 0; }
	st_state("install");
	{ WCHAR *paths[1], *deps[1]; paths[0] = mainfile; deps[0] = depdir; rc = cmd_add(paths, 1, deps, nfw ? 1 : 0, force_update, any_os); }
out:
	rm_tree(dir); free(L.e);
	if (!rc) st_shell_sync();
	st_state(rc ? "failed" : "done");
	return rc;
}
