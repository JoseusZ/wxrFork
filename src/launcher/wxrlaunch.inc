/* wxrlaunch.inc - starting a packaged app of a WXR root on Windows 7 (shared by wxrrun --wxr and the broker wxrsvc --wxr).
   The includer defines WXR_OUT(fmt, ...) for log lines.
   1. Windows 7's CreateProcess refuses (error 193) an exe whose subsystem version is above 6.1. kernel32 checks the version it gets back from
      NtCreateUserProcess (PS_ATTRIBUTE_IMAGE_INFO -> SECTION_IMAGE_INFORMATION): kernel32's import of NtCreateUserProcess is hooked in this
      process and the reported version lowered to 6.1. The file is not touched. (Under VxKex, kernel32 is already patched by VxKex.)
   2. The app starts suspended; its in-memory import directory is replaced by one import of wxrsys.dll (found through PATH = <root>\Layer).
      wxrsys's DllMain binds the exe's real imports and every WXR module after it (wxrldr.inc).
   3. Activation by AUMID ("<PackageFamilyName>!<AppId>", as Win10's ApplicationActivationManager): the user's registered packages
      (<root>\Users\<user>\packages.ini) and package records (<root>\ProgramData\Packages\<full>.ini [applications] Id=Executable|EntryPoint). */
/* malloc/free/snprintf are used below.  The includer (wxrrun.c) pulls in <stdlib.h>, but the
   broker path (src\broker\wxrsvc.c -> wxrbroker.inc -> this file) does not, and without the
   prototype MSVC assumes malloc returns int: on x64 the 32-bit value would be truncated and
   the pointer would be garbage (C4013 + C4312).  Include it here so the file is self-contained. */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
typedef LONG (NTAPI *PFN_NCUP_)(PHANDLE, PHANDLE, ACCESS_MASK, ACCESS_MASK, PVOID, PVOID, ULONG, ULONG, PVOID, PVOID, PVOID);
static PFN_NCUP_ g_ncup;
typedef struct { ULONG_PTR Attribute; SIZE_T Size; ULONG_PTR Value; PSIZE_T ReturnLength; } PSATTR_;
static LONG NTAPI hk_ncup(PHANDLE ph, PHANDLE th, ACCESS_MASK pa, ACCESS_MASK ta, PVOID poa, PVOID toa, ULONG pf, ULONG tf, PVOID pp, PVOID ci, PVOID al)
{
    LONG st = g_ncup(ph, th, pa, ta, poa, toa, pf, tf, pp, ci, al);
    if (st >= 0 && al) {
        SIZE_T total = *(SIZE_T *)al, n = (total - sizeof(SIZE_T)) / sizeof(PSATTR_), i; PSATTR_ *a = (PSATTR_ *)((BYTE *)al + sizeof(SIZE_T));
        for (i = 0; i < n; i++) if ((a[i].Attribute & 0x3FFFF) == 6 /* PsAttributeImageInfo */ && a[i].Value && a[i].Size >= 0x30) {
            USHORT *mi = (USHORT *)((BYTE *)a[i].Value + 0x24), *ma = mi + 1;
            if (*ma > 6 || (*ma == 6 && *mi > 1)) { WXR_OUT("  [wxr]  exe subsystem version %u.%u reported to kernel32 as 6.1 (file unchanged)\n", *ma, *mi); *ma = 6; *mi = 1; } }
    }
    return st;
}
static void *iat_patch(HMODULE mod, const char *dll, const char *fn, void *hook)
{
    BYTE *b = (BYTE *)mod; IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); IMAGE_IMPORT_DESCRIPTOR *id; DWORD old;
    if (!nt->OptionalHeader.DataDirectory[1].VirtualAddress) return NULL;
    for (id = (IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress); id->Name; id++) {
        ULONGLONG *ilt, *iat; int i; if (_stricmp((const char *)(b + id->Name), dll)) continue;
        ilt = (ULONGLONG *)(b + (id->OriginalFirstThunk ? id->OriginalFirstThunk : id->FirstThunk)); iat = (ULONGLONG *)(b + id->FirstThunk);
        for (i = 0; ilt[i]; i++) if (!(ilt[i] >> 63) && !strcmp((const char *)(b + (DWORD)ilt[i] + 2), fn)) {
            void *o = (void *)iat[i]; if (!VirtualProtect(&iat[i], 8, PAGE_READWRITE, &old)) return NULL; iat[i] = (ULONGLONG)hook; VirtualProtect(&iat[i], 8, old, &old); return o; }
    }
    return NULL;
}
typedef LONG (NTAPI *PFN_NtQIP_)(HANDLE, int, PVOID, ULONG, PULONG);
/* The import block that replaces the exe's own import directory in memory.
   Its layout is fixed and small:
      0   : IMAGE_IMPORT_DESCRIPTOR[2]   40 bytes (one real descriptor + the NULL terminator)
      48  : ILT entry                    8 bytes  (RVA of the hint/name)
      64  : IAT entry                    8 bytes  (RVA of the hint/name)
      80  : hint (2 bytes) + "WxrUnimpl" + NUL
      112 : the dll name
   The largest name written here is "wxrsys.dll" (10 chars), so the block needs 112 + 10 + 1 = 123
   bytes.  It used to be a fixed 512, which made the injection fail on any exe whose writable
   section had less than 512 bytes of slack: the Windows 10 Calculator (Calculator.exe, build
   10.1804.11545.0) has only 240, and it could not be started at all
   ("no slack in a writable section of the exe for the import block"). */
#define WXR_IB_ILT   48
#define WXR_IB_IAT   64
#define WXR_IB_HINT  80
#define WXR_IB_NAME  112
#define WXR_IB_NEED  (WXR_IB_NAME + 32 + 1)   /* 145: room for a dll name up to 32 chars */
static int wxr_inject(HANDLE proc, const char *dll)
{
    PFN_NtQIP_ q = (PFN_NtQIP_)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess");
    struct { LONG st; PVOID peb; ULONG_PTR aff, prio, pid, ppid; } pbi; ULONG_PTR base = 0; SIZE_T n; IMAGE_DOS_HEADER dos; IMAGE_NT_HEADERS64 nt; BYTE blk[WXR_IB_NEED]; BYTE *rb = NULL; DWORD rva, old, best = 0; size_t need;
    memset(&pbi, 0, sizeof pbi);
    if (!q || q(proc, 0, &pbi, sizeof pbi, NULL) < 0 || !ReadProcessMemory(proc, (BYTE *)pbi.peb + 0x10, &base, 8, &n)) { WXR_OUT("  [wxr]  cannot read the PEB\n"); return 0; }
    if (!ReadProcessMemory(proc, (void *)base, &dos, sizeof dos, &n) || !ReadProcessMemory(proc, (void *)(base + dos.e_lfanew), &nt, sizeof nt, &n)) { WXR_OUT("  [wxr]  cannot read the exe headers\n"); return 0; }
    /* the block goes into the slack at the end of a writable section (VxKex refuses import tables outside the image:
       STATUS_IMPORT_TABLE_TAMPERING_DETECTED; the loader writes the IAT, so the section must be writable) */
    /* the exact number of bytes needed depends on the length of the dll name, so a section with
       less room than the whole block can still be used. */
    need = WXR_IB_NAME + strlen(dll) + 1;
    if (need > sizeof blk) need = sizeof blk;
    { IMAGE_SECTION_HEADER sh[96]; int ns = nt.FileHeader.NumberOfSections, s;
      if (!ReadProcessMemory(proc, (void *)(base + dos.e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader), sh, ns * sizeof sh[0], &n)) { WXR_OUT("  [wxr]  cannot read the section table\n"); return 0; }
      for (s = 0; s < ns && !rb; s++) { DWORD vs = sh[s].Misc.VirtualSize ? sh[s].Misc.VirtualSize : sh[s].SizeOfRawData, start = (sh[s].VirtualAddress + vs + 15) & ~15u, end = (sh[s].VirtualAddress + vs + 0xFFF) & ~0xFFFu;
        if ((sh[s].Characteristics & IMAGE_SCN_MEM_WRITE) && end > start && end - start >= need) rb = (BYTE *)(base + start);
        else if ((sh[s].Characteristics & IMAGE_SCN_MEM_WRITE) && end > start && end - start > best) best = end - start; } }
    if (!rb) { WXR_OUT("  [wxr]  no slack in a writable section of the exe for the import block (need %lu bytes, the largest writable section has %lu)\n", (unsigned long)need, (unsigned long)best); return 0; }
    rva = (DWORD)((ULONG_PTR)rb - base); memset(blk, 0, sizeof blk);
    /* 0: 2 descriptors (40)  48: ILT  64: IAT  80: hint+name  112: dll name */
    { IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)blk; d->OriginalFirstThunk = rva + WXR_IB_ILT; d->Name = rva + WXR_IB_NAME; d->FirstThunk = rva + WXR_IB_IAT; }
    *(ULONGLONG *)(blk + WXR_IB_ILT) = rva + WXR_IB_HINT; *(ULONGLONG *)(blk + WXR_IB_IAT) = rva + WXR_IB_HINT;
    memcpy(blk + WXR_IB_HINT + 2, "WxrUnimpl", 11);
    /* the name is copied bounded by the space actually reserved (need - WXR_IB_NAME), not by the
       whole buffer, so the written block never exceeds the slack that was found */
    { size_t nlen = need - WXR_IB_NAME; if (nlen > 32) nlen = 32; memcpy(blk + WXR_IB_NAME, dll, nlen); blk[WXR_IB_NAME + nlen] = 0; }
    if (!VirtualProtectEx(proc, rb, need, PAGE_READWRITE, &old) || !WriteProcessMemory(proc, rb, blk, need, &n)) { WXR_OUT("  [wxr]  cannot write the import block (%lu)\n", GetLastError()); return 0; }
    VirtualProtectEx(proc, rb, need, old, &old);
    nt.OptionalHeader.DataDirectory[1].VirtualAddress = rva; nt.OptionalHeader.DataDirectory[1].Size = 40;
    nt.OptionalHeader.DataDirectory[11].VirtualAddress = 0; nt.OptionalHeader.DataDirectory[11].Size = 0;
    if (!VirtualProtectEx(proc, (void *)(base + dos.e_lfanew), sizeof nt, PAGE_READWRITE, &old) || !WriteProcessMemory(proc, (void *)(base + dos.e_lfanew), &nt, sizeof nt, &n)) { WXR_OUT("  [wxr]  cannot patch the exe headers (%lu)\n", GetLastError()); return 0; }
    VirtualProtectEx(proc, (void *)(base + dos.e_lfanew), sizeof nt, old, &old);
    WXR_OUT("  [wxr]  exe at %p: imports replaced in memory by %s (block at %p)\n", (void *)base, dll, rb);
    return 1;
}
/* VxKex is enabled per exact exe path (IFEO\<name>\VxKex_*\FilterFullPath + VerifierDlls=kexdll.dll), or inherited from a VxKex parent */
static int vxkex_enabled(const char *exe)
{
    char key[400], sub[200], v[MAX_PATH]; const char *b = strrchr(exe, '\\'); HKEY k, s; DWORD i, n, t; int ok = 0;
    if (GetModuleHandleA("KexDll.dll")) return 2;   /* this process runs under VxKex: children inherit it */
    snprintf(key, sizeof key, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\%s", b ? b + 1 : exe);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ | KEY_WOW64_64KEY, &k)) return 0;
    for (i = 0; !ok && (n = sizeof sub, RegEnumKeyExA(k, i, sub, &n, NULL, NULL, NULL, NULL)) == 0; i++) {
        if (RegOpenKeyExA(k, sub, 0, KEY_READ | KEY_WOW64_64KEY, &s)) continue;
        n = sizeof v; if (!RegQueryValueExA(s, "FilterFullPath", NULL, &t, (BYTE *)v, &n) && !_stricmp(v, exe)) {
            n = sizeof v; if (!RegQueryValueExA(s, "VerifierDlls", NULL, &t, (BYTE *)v, &n) && strstr(_strlwr(v), "kexdll")) ok = 1; }
        RegCloseKey(s); }
    RegCloseKey(k); return ok;
}
/* the environment every app of the root inherits (set once in this process) */
static int wxr_env(const char *root)
{
    static int done; char p[MAX_PATH], *path; DWORD n;
    if (done) return 1;
    snprintf(p, sizeof p, "%s\\Layer\\wxrsys.dll", root); if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) { WXR_OUT("  [wxr]  %s is missing (install the layer)\n", p); return 0; }
    SetEnvironmentVariableA("WXR_LOADER", "1"); SetEnvironmentVariableA("WXR_ROOT", root);
    snprintf(p, sizeof p, "%s\\WindowsApps", root); SetEnvironmentVariableA("WXR_PACKAGE_STORE", p);
    n = GetEnvironmentVariableA("PATH", NULL, 0); path = (char *)malloc((size_t)n + 2 * MAX_PATH + 32); if (!path) return 0;
    { char *old = (char *)malloc((size_t)n + 1); GetEnvironmentVariableA("PATH", old, n + 1); _snprintf(path, (size_t)n + 2 * MAX_PATH + 31, "%s\\Layer;%s;%s\\Windows\\System32", root, old, root); free(old); }
    SetEnvironmentVariableA("PATH", path); free(path);
    if (!GetModuleHandleA("KexDll.dll")) {
        g_ncup = (PFN_NCUP_)iat_patch(GetModuleHandleA("kernel32.dll"), "ntdll.dll", "NtCreateUserProcess", (void *)hk_ncup);
        if (!g_ncup) WXR_OUT("  [wxr]  cannot hook kernel32's NtCreateUserProcess: exes with a Win10 subsystem version will fail with error 193\n"); }
    done = 1; return 1;
}
/* starts exe (suspended, layer injected, resumed). Returns the process id or 0; err gets a message. */
static DWORD wxr_start_exe(const char *root, const char *exe, const char *args, int debug, PROCESS_INFORMATION *pio, char *err, int ecap)
{
    char cmd[4096], dir[MAX_PATH], *s; STARTUPINFOA si; PROCESS_INFORMATION pi; int vk = vxkex_enabled(exe);
    if (!vk) { _snprintf(err, ecap, "VxKex is not enabled for %s (and the launcher does not run under VxKex)", exe); return 0; }
    if (!wxr_env(root)) { _snprintf(err, ecap, "the WXR layer is not installed in %s\\Layer", root); return 0; }
    _snprintf(cmd, sizeof cmd, "\"%s\"%s%s", exe, args && *args ? " " : "", args ? args : ""); cmd[sizeof cmd - 1] = 0;
    lstrcpynA(dir, exe, MAX_PATH); if ((s = strrchr(dir, '\\'))) *s = 0;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_SUSPENDED | (debug ? DEBUG_ONLY_THIS_PROCESS : 0), NULL, dir, &si, &pi)) { _snprintf(err, ecap, "CreateProcess(%s) failed, error %lu", exe, GetLastError()); return 0; }
    if (!wxr_inject(pi.hProcess, "wxrsys.dll")) { TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); _snprintf(err, ecap, "could not attach the layer to %s", exe); return 0; }
    ResumeThread(pi.hThread);
    if (pio) *pio = pi; else { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    return pi.dwProcessId;
}
/* Split a PackageFullName into its parts.
 *
 * The format is Name_Version_Arch_ResourceId_PublisherId, but the ResourceId may be empty
 * (a package with no resource id), and the Name may itself contain underscores (for
 * example "Microsoft.VCLibs.140.00" has none, but "Microsoft.UI.Xaml.2.7" does).  The
 * PublisherId is the last field and never contains an underscore, and the Arch is the
 * field before it.
 *
 * The old code used two sscanf patterns, one for a non-empty ResourceId and one for an
 * empty one.  sscanf cannot tell "the field was empty" from "the pattern did not match",
 * so a key with an empty ResourceId only worked by accident (the first scan failed on the
 * empty field and fell through to the second pattern), and any other shape of key was
 * silently skipped - which showed up as "package family X is not registered" for a package
 * that WAS installed.
 *
 * So: split the key on '_' from the RIGHT.  The last field is the PublisherId, the one
 * before it is the ResourceId (possibly empty), and everything before that is
 * Name_Version_Arch, which we split on '_' from the LEFT.
 *
 * Returns 1 on success.  All outputs are set to "" when the key does not have the shape. */
static int wxr_split_fullname(const char *key, char *name, size_t name_cap,
                              char *ver, size_t ver_cap, char *arch, size_t arch_cap,
                              char *rid, size_t rid_cap, char *pid, size_t pid_cap)
{
    const char *us_pid = NULL, *us_rid = NULL, *us_arch = NULL, *us_ver = NULL, *q;
    size_t n;
    if (!key || !key[0]) return 0;
    if (name && name_cap) name[0] = 0;
    if (ver && ver_cap) ver[0] = 0;
    if (arch && arch_cap) arch[0] = 0;
    if (rid && rid_cap) rid[0] = 0;
    if (pid && pid_cap) pid[0] = 0;

    /* The underscores, from the right:
         us_pid  - the last '_'      -> PublisherId is after it
         us_rid  - the one before    -> ResourceId is between us_rid and us_pid (may be empty)
         us_arch - the one before    -> Arch is between us_arch and us_rid
         us_ver  - the one before    -> Version is between us_ver and us_arch
       Everything before us_ver is the Name (it may contain underscores itself). */
    for (q = key; *q; q++) if (*q == '_') us_pid = q;
    if (!us_pid) return 0;                               /* no underscore at all: not a full name */
    if (pid && pid_cap) { n = strlen(us_pid + 1); if (n >= pid_cap) n = pid_cap - 1; memcpy(pid, us_pid + 1, n); pid[n] = 0; }
    if (us_pid == key) return 0;

    for (q = key; q < us_pid; q++) if (*q == '_') us_rid = q;
    if (us_rid) { if (rid && rid_cap) { n = (size_t)(us_pid - us_rid - 1); if (n >= rid_cap) n = rid_cap - 1; memcpy(rid, us_rid + 1, n); rid[n] = 0; } }
    else if (rid && rid_cap) rid[0] = 0;                /* no ResourceId field at all */
    if (!us_rid) us_rid = us_pid;

    for (q = key; q < us_rid; q++) if (*q == '_') us_arch = q;
    if (!us_arch) return 0;                             /* need at least Name_Version_Arch */
    if (arch && arch_cap) { n = (size_t)(us_rid - us_arch - 1); if (n >= arch_cap) n = arch_cap - 1; memcpy(arch, us_arch + 1, n); arch[n] = 0; }

    for (q = key; q < us_arch; q++) if (*q == '_') us_ver = q;
    if (!us_ver) return 0;                              /* need at least Name_Version */
    if (ver && ver_cap) { n = (size_t)(us_arch - us_ver - 1); if (n >= ver_cap) n = ver_cap - 1; memcpy(ver, us_ver + 1, n); ver[n] = 0; }
    if (name && name_cap) { n = (size_t)(us_ver - key); if (n >= name_cap) n = name_cap - 1; memcpy(name, key, n); name[n] = 0; }
    return 1;
}

/* AUMID -> exe path and the -ServerName argument. Highest registered version of the family wins. */
static int wxr_resolve_aumid(const char *root, const char *aumid, char *exe, char *server, char *err, int ecap)
{
    char fam[200], app[100], user[128] = "", regf[MAX_PATH], keys[32768], *k, best[300] = "", bestv[64] = ""; DWORD un = sizeof user; const char *bang = strchr(aumid, '!');
    if (!bang || bang - aumid >= (int)sizeof fam) { _snprintf(err, ecap, "'%s' is not an AUMID (PackageFamilyName!AppId)", aumid); return 0; }
    memcpy(fam, aumid, bang - aumid); fam[bang - aumid] = 0; lstrcpynA(app, bang + 1, sizeof app);
    GetUserNameA(user, &un); _snprintf(regf, MAX_PATH, "%s\\Users\\%s\\packages.ini", root, user);
    if (!GetPrivateProfileStringA("registered", NULL, "", keys, sizeof keys, regf)) { _snprintf(err, ecap, "no packages registered for %s (%s)", user, regf); return 0; }
    for (k = keys; *k; k += strlen(k) + 1) {   /* Name_Version_Arch_ResourceId_PublisherId; family = Name_PublisherId */
        char nm[200], ver[64], arch[32], rid[64], pid[64], f2[300], rec[MAX_PATH], is[16];
        if (!wxr_split_fullname(k, nm, sizeof nm, ver, sizeof ver, arch, sizeof arch, rid, sizeof rid, pid, sizeof pid)) continue;
        _snprintf(f2, sizeof f2, "%s_%s", nm, pid); if (_stricmp(f2, fam)) continue;
        _snprintf(rec, MAX_PATH, "%s\\ProgramData\\Packages\\%s.ini", root, k);
        GetPrivateProfileStringA("package", "IsResourcePackage", "", is, sizeof is, rec); if (!_stricmp(is, "True")) continue;
        GetPrivateProfileStringA("package", "IsFramework", "", is, sizeof is, rec); if (!_stricmp(is, "True")) continue;
        { int a[4] = {0}, b[4] = {0}, j, newer = !best[0]; sscanf(ver, "%d.%d.%d.%d", &a[0], &a[1], &a[2], &a[3]); sscanf(bestv, "%d.%d.%d.%d", &b[0], &b[1], &b[2], &b[3]);
          for (j = 0; j < 4 && !newer; j++) { if (a[j] != b[j]) { newer = a[j] > b[j]; break; } }
          if (newer) { lstrcpynA(best, k, sizeof best); lstrcpynA(bestv, ver, sizeof bestv); } }
    }
    if (!best[0]) {
        /* The family is not registered for this user.  That has two very different causes
           and the user needs to know which one it is:
             - the package is staged on disk but not registered for this user  -> a bug or a
               half-finished install; re-registering it is the fix.
             - the package is not in the store at all                          -> it has to be
               downloaded first, and we can say exactly how.
           We look in the store's own record (<root>\ProgramData\Packages) to tell them apart,
           and when it is missing we hand the user the command that downloads it. */
        char staged[MAX_PATH], how[512];
        int known = 0;
        how[0] = 0;
        for (k = keys; *k; k += strlen(k) + 1) {
            char nm[200], ver[64], arch[32], rid[64], pid[64], f2[300];
            if (!wxr_split_fullname(k, nm, sizeof nm, ver, sizeof ver, arch, sizeof arch, rid, sizeof rid, pid, sizeof pid)) continue;
            _snprintf(f2, sizeof f2, "%s_%s", nm, pid); if (_stricmp(f2, fam)) continue;
            _snprintf(staged, MAX_PATH, "%s\\ProgramData\\Packages\\%s.ini", root, k);
            if (GetFileAttributesA(staged) != INVALID_FILE_ATTRIBUTES) { known = 1; break; }
        }
        if (known)
            _snprintf(err, ecap, "package family %s is installed but not registered for %s; "
                                 "re-register it with: wxrpkg add <the .appx/.msix of %s> "
                                 "(or reinstall the app from the WXR Store)", fam, user, fam);
        else
            _snprintf(err, ecap, "package family %s is not installed; download and install it with: "
                                 "wxrpkg store %s", fam, fam);
        return 0;
    }
    { char rec[MAX_PATH], loc[MAX_PATH], ent[400], *bar;
      _snprintf(rec, MAX_PATH, "%s\\ProgramData\\Packages\\%s.ini", root, best);
      GetPrivateProfileStringA("package", "InstallLocation", "", loc, sizeof loc, rec);
      if (!GetPrivateProfileStringA("applications", app, "", ent, sizeof ent, rec)) { _snprintf(err, ecap, "%s has no application '%s'", best, app); return 0; }
      if ((bar = strchr(ent, '|'))) *bar = 0;
      if (!ent[0]) { _snprintf(err, ecap, "%s!%s has no executable (not supported yet)", best, app); return 0; }
      _snprintf(exe, MAX_PATH, "%s\\%s", loc, ent);
      /* GDK titles: the Application is GameLaunchHelper.exe, which needs the Win10 game-filter driver (gameflt) and exits with
         ERROR_NOT_SUPPORTED. Their content is already loose on disk, so start the game's own executable instead: the first
         <Executable Name="..."> of MicrosoftGame.config (Minecraft for Windows: Minecraft.Windows.exe). */
      if (!_stricmp(ent, "GameLaunchHelper.exe")) { char cfg[MAX_PATH], buf[16384], *p, *q; DWORD got = 0; HANDLE f;
        _snprintf(cfg, MAX_PATH, "%s\\MicrosoftGame.config", loc);
        f = CreateFileA(cfg, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) { ReadFile(f, buf, sizeof buf - 1, &got, NULL); CloseHandle(f); buf[got] = 0;
          if ((p = strstr(buf, "<Executable ")) && (p = strstr(p, "Name=\"")) && (q = strchr(p += 6, '"')) && q - p > 0 && q - p < 200) {
            *q = 0; _snprintf(exe, MAX_PATH, "%s\\%s", loc, p); } } }
      /* Win10 passes the app's registered WinRT server name; ours is made up the same shape (wxrshell accepts any) */
      _snprintf(server, 200, "-ServerName:%s.AppXwxr%.24s.mca", app, fam); }
    return 1;
}
