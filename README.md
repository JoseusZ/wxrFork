# WXR — MSVC / Visual Studio Community 2026 port

This is a **pure MSVC** port of the [timedevice/wxr](https://github.com/timedevice/wxr) native
codebase. The original is built with MinGW-w64 (`gcc`) driven by `build.ps1`; this tree builds
the same code with the **MSVC toolchain** through a Visual Studio 2026 solution, with no MinGW,
no GNU `as`, and no Python in the build.

The overriding requirement is that **every produced binary must load and run on Windows 7 SP1
x64**.

---

> ## Roadmap
>
> The development plan for this fork lives in **[HOJA-DE-RUTA.md](HOJA-DE-RUTA.md)** (Spanish).
> It is organised around a single north-star objective: **make any UWP / WinUI 3 / GDK app from
> Windows 10 or Windows 11 run natively on Windows 7 SP1 x64**.
>
> It is organised in 11 phases (0-10), each with an explicit exit criterion, an effort estimate and
> a "does it break anything?" verdict. Highlights:
>
> - **Phase 1** - CI + a real test suite for the loader (the 32-bit RVA arithmetic is the riskiest
>   code in the project) + the remaining warning triage.
> - **Phase 2** - multi-version ISO support (Windows 10 22H2 *and* Windows 11). Partly done: the
>   build-tier gate and the feature-detects are already in place.
> - **Phase 3** - generalise the fixups away from hardcoded RVAs. Two of them
>   (wxr_fix_titlebar, wxr_fix_winui_input) currently patch memory **without** validating the
>   prologue, which is a real corruption risk on a Windows 11 ISO.
> - **Phase 4** - make the import binding scale: generate the api-set table, and report unresolved
>   imports so they can be fixed instead of discovered by crashing apps.
> - **Phase 8** - a **new** graphical manager UI for installing, removing, launching apps and
>   creating shortcuts. It drives the existing CLI; the current .NET 3.5 setup wizard is left
>   untouched.
>
> **[hallazgos.md](hallazgos.md)** records the findings, defects and decisions behind this port.

---

## 1. Building

### From a developer command prompt

```cmd
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
"C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" ^
	"C:\Users\JoseusZPC\source\repos\WxrFork0\WxrFork0.slnx" ^
	/t:Rebuild /p:Configuration=Retail /p:Platform=x64 /v:m /nologo /nr:false /m:1
```

> **`/nr:false /m:1`** — the default MSBuild node-reuse can leave orphaned `cl.exe` processes
> hanging at 0 % CPU on this machine, after which the build appears to stall forever. Disabling
> node reuse and running single-node avoids it. These flags are optional on other machines.

### From Visual Studio

Open `WxrFork0.slnx` (VS 18 / Community 2026 supports the `.slnx` XML solution format natively)
and pick the `Retail|x64` or `Release|x64` configuration.

> **Note** — MSBuild 18.12 rejects a `.slnx` and a `.vcxproj` in the same command line
> (MSB1008). Pass only the `.slnx` when building the whole solution; build individual
> `.vcxproj` files from the IDE instead.

### Producing the shipping package (`out\release\` + `out\release.zip`)

**Building the solution produces the shipping package.** There is no separate step, no script
and no extra command to remember.

```cmd
MSBuild.exe WxrFork0.slnx /t:Rebuild /p:Configuration=Retail /p:Platform=x64
```

...or *Build Solution* in the IDE (Ctrl+Shift+B). Either way the log ends with:

```
release: ...\out\release.zip
release: ...\out\release\ - 57 files
Unpack it on the Windows 7 machine and run WxrInstaller.exe.
```

Result:

```
out\release\          57 files, the official release layout
out\release.zip       ~1.9 MB, 57 entries, zero .pdb files
```

#### How the packaging is wired

Three pieces, all native MSBuild:

| Piece | File | Role |
|---|---|---|
| Payload staging | `src/wxrsetup/wxrsetup.vcxproj`, `src/wxrpkg/wxrpkg.vcxproj` | After each project builds, its non-code payload (wimlib, licences, the Appx PowerShell module, `layer.txt`, ...) is copied next to its binary, so `out\xrsetup\` and `out\layer\` are complete, self-contained directories |
| Packaging logic | `src/package/package.proj` | The copy/zip steps themselves - a faithful re-implementation of upstream `scripts/make-release.ps1` |
| Host | `src/wxrpkg/wxrpkg.vcxproj` | A real `Application` project that carries a `ProjectReference` to all 13 other producers and an `AfterTargets="Build"` target that invokes `package.proj` |

The host lives inside `wxrpkg` on purpose. An earlier revision used a separate
`src/package/package.vcxproj` with `ConfigurationType=Utility`. A `Utility` project has no
compiler output, and the Visual Studio IDE does **not** reliably run its `Build` target - so the
`BeforeTargets="Build"` hook that invoked the packaging simply never fired when the user pressed
Ctrl+Shift+B. Every binary was produced, but `out\release\` and `out\release.zip` never appeared.
Hosting the packaging on `wxrpkg` - a project the IDE always builds - fixes that for good.

The `ProjectReference` list exists because **MSBuild does not guarantee the order in which the
projects of a solution are built**. A project that merely lives in the solution could run before
the binaries it has to copy exist. Declaring a `ProjectReference` to every producer fixes that: the
references are always built first.

> **Do not move the packaging back into a `Utility` project.** The IDE skips `Utility` projects
> during a solution build, and the release bundle silently stops being produced.

#### Why `package.proj` copies an explicit file list

Upstream copies `out\layer\*` with a wildcard. That is harmless under MinGW, which produces no
PDBs, but MSVC always writes a `*.pdb` next to every binary - a wildcard would ship ~10 MB of
debug symbols inside the release. `package.proj` therefore copies an explicit list (or a glob
that filters `*.pdb` / `*.ilk`), so the release tree matches the official one exactly.

#### Building the package on its own

`package.proj` can still be built directly, which is handy when iterating on the layout:

```cmd
MSBuild.exe src\package\package.proj /t:Rebuild /p:Configuration=Release /p:Platform=x64
```

This requires the other projects to have been built at least once (it fails with an explicit
"build the solution first" message otherwise).
### Environment used

| Component | Version |
|---|---|
| Visual Studio | Community 2026, 18.12.12412.261 |
| MSVC | 14.52.37025 |
| Windows SDK | 10.0.26100.0 |
| MASM (`ml64.exe`) | 14.52.37025, `Hostx64\x64` |
| MSBuild | `MSBuild\Current\Bin\amd64\MSBuild.exe` |

---

## 2. Layout

```
WxrFork0/
├── WxrFork0.slnx                 # VS18 XML solution: 13 native projects + .NET installer
├── Directory.Build.props         # defines $(WxrRepoRoot) - the repo root for every project
├── README.md                        # this file
├── hallazgos.md                    # technical findings: architecture, defects found, warnings triage
├── deps/                         # prebuilt third-party binaries (dbghelp.dll, libwim-15.dll)
├── data/ordmap/                  # 31 DLL ordinal-map tables used by the layer
├── out/                          # build output + the assembled runtime layout
└── src/
	├── layer/                    # the WXR layer (wxrsys.dll): wxrsys.c + *.inc + wxrsys_asm.asm
	├── dcomp/                    # dcomp.dll
	├── wxrstub/                  # wxrstub.dll (+ gen/rt_gen.c, the committed generator output)
	├── launcher/                 # wxr.exe / wxrrun.exe / wxrsvc.exe / wxruninstall.exe
	├── broker/                   # wxrsvc.exe
	├── wxrpkg/                   # wxrpkg.exe
	├── wxrsetup/                 # wxrsetup.exe
	├── msa/                      # wxrsignin.exe
	├── tools/                    # exprcheck.exe / symname.exe / symq.exe
	├── installer/WxrInstaller/   # .NET Framework 3.5 WinForms installer
	└── package/package.proj      # MSBuild packaging logic → out\release\ + out\release.zip
									#   (invoked by wxrpkg.vcxproj, not by the solution)
```

### The 14 projects

| Project | Output | Configuration notes |
|---|---|---|
| `src/wxrsys/wxrsys.vcxproj` | `out\sysdll\wxrsys.dll` | has its own `Retail` configuration (`WXR_RETAIL`) |
| `src/dcomp/dcomp.vcxproj` | `out\dcomp\dcomp.dll` | has its own `Retail` configuration (`WXR_RETAIL`) |
| `src/wxrstub/wxrstub.vcxproj` | `out\wxrstub.dll` | has its own `Retail` configuration (`WXR_RETAIL`) |
| `src/wxrsvc/wxrsvc.vcxproj` | `out\wxrsvc.exe` | has its own `Retail` configuration (`WXR_RETAIL`) |
| `src/wxr/wxr.vcxproj` | `out\wxr.exe` | `Retail` maps to `Release` |
| `src/wxrrun/wxrrun.vcxproj` | `out\wxrrun.exe` | `Retail` maps to `Release` |
| `src/wxruninstall/wxruninstall.vcxproj` | `out\wxruninstall.exe` | `Retail` maps to `Release` |
| `src/wxrsignin/wxrsignin.vcxproj` | `out\msa\wxrsignin.exe` | `Retail` maps to `Release` |
| `src/wxrpkg/wxrpkg.vcxproj` | `out\layer\wxrpkg.exe` | `Retail` maps to `Release`; **also hosts the release packaging** (see below) |
| `src/wxrsetup/wxrsetup.vcxproj` | `out\wxrsetup\wxrsetup.exe` | `Retail` maps to `Release` |
| `src/exprcheck/exprcheck.vcxproj` | `out\tools\exprcheck.exe` | `Retail` maps to `Release` |
| `src/symname/symname.vcxproj` | `out\tools\symname.exe` | `Retail` maps to `Release` |
| `src/symq/symq.vcxproj` | `out\tools\symq.exe` | `Retail` maps to `Release` |
| `src/installer/WxrInstaller/WxrInstaller.csproj` | `…\bin\Release\WxrInstaller.exe` | .NET Framework 3.5 WinForms, `AnyCPU`, `requireAdministrator` |

`out\release\` (57 files) and `out\release.zip` are produced by the `BuildReleasePackage` target
inside `src/wxrpkg/wxrpkg.vcxproj`, which invokes `src/package/package.proj` after the build.

> **Why the packaging is not a project of its own** - the VS18 solution parser only recognises a
> fixed list of project extensions (`.vcxproj`, `.csproj`, ...). A bare `.proj` is **not** in that
> list, and neither is the friendly name `SharedMSBuildProjectFiles`; both produce
> `error MSB4025: ProjectType '<name>' not found`. A `.vcxproj` of `ConfigurationType` `Utility` is
> accepted, but **the IDE skips `Utility` projects during a solution build**, so its
> `BeforeTargets="Build"` hook never fired and no release bundle was produced. Hosting the
> packaging on `wxrpkg` (a real `Application` project the IDE always builds) removes that
> failure mode while keeping the `ProjectReference`-based build-order guarantee.
`Retail` exists because the four runtime DLLs use `WXR_RETAIL` to switch the layer's diagnostic
logging off; the remaining tools have no logging to disable, so their `Retail` configuration
simply resolves to `Release`.

### 2.1 Where the build output goes

Every project writes to `$(WxrRepoRoot)out\...` and `$(WxrRepoRoot)obj\...`, where
`$(WxrRepoRoot)` is defined once in `Directory.Build.props` at the repo root:

```xml
<!-- Directory.Build.props -->
<PropertyGroup>
  <WxrRepoRoot>$(MSBuildThisFileDirectory)</WxrRepoRoot>
</PropertyGroup>
```

> **Why not `$(SolutionDir)`?** `$(SolutionDir)` is a reserved MSBuild property that is only set
> while MSBuild is driving a **solution** build. Build a single project from the IDE
> ("Rebuild Project") or from the command line and `$(SolutionDir)` expands to the empty
> string, so `$(SolutionDir)out\dcomp\` collapses to `out\dcomp\` **relative to the project
> folder** - the binaries end up scattered in `src\<name>\out\...` instead of the repo's
> `out\`. `$(MSBuildThisFileDirectory)` always points at the file that declares it, so it is
> correct in every context.

> `Directory.Build.props` is auto-imported by `Microsoft.Common.props` **before**
> `Microsoft.Cpp.Default.props`. Do **not** also add an explicit `<Import>` of it in the
> `.vcxproj` files - that produces `warning MSB4011` (double import).

---

## 3. MSVC-vs-MinGW changes, and why

### 3.1 Build-flag translations

| MinGW (`build.ps1`) | MSVC |
|---|---|
| `-O2` | `<Optimization>MaxSpeed</Optimization>` |
| `-static` (static libgcc) | `<RuntimeLibrary>MultiThreaded</RuntimeLibrary>` (**`/MT`**) |
| `-municode` + `-mwindows` | `<SubSystem>Windows</SubSystem>` + `UNICODE` + `<EntryPointSymbol>wmainCRTStartup</EntryPointSymbol>` |
| `-w` | `<TurnOffAllWarnings>true</TurnOffAllWarnings>` |
| `_WIN32_WINNT=0x0601` | `<WINVER>0x0601</WINVER>` (Win7 SP1 target) |
| `.inc` files | `<ClInclude>` (never compiled standalone) |
| `-l<lib>` | `<AdditionalDependencies>` |
| `-Wl,--export-all-symbols` (MinGW default for `gcc -shared`) | `__declspec(dllexport)` — already used throughout the layer |

The **static CRT (`/MT`)** is deliberate: Win7 must not depend on a redistributable, and
`msvcrt.dll` on Win7 is older than the Win10 `msvcrt.dll` the SDK headers assume.

### 3.2 Source-level conversions

| Change | Reason |
|---|---|
| `__builtin_return_address(level)` → `WXR_RETURN_ADDRESS()` (`src/layer/wxr_compat.h`) | GCC builtin; MSVC has `*(void**)_AddressOfReturnAddress()` |
| `wcsdup_n` → `wcsdup` | MSVC has no `wcsdup_n` |
| `static const char *const a[];` tentative definition → real definition in `wxractivation.inc` | MSVC rejects incomplete-type tentative definitions (C2133); GCC accepts them |
| `__declspec(dllexport)` added to forward declarations (`wxrapisets.inc:212`) | MSVC C2375 "new definition; different linkage" when the declaration and the definition disagree on `dllexport` |
| `CreateFileW` / `GetModuleHandleW` / `LoadLibraryExW` renamed to `Wxr*` and re-exported via `.def` forwarders | MSVC's `kernel32.lib` defines these **strongly**; MinGW's import libs are **weak**, so the original build could define them locally. See §3.3 |
| `WindowsCreateString` / `WindowsDeleteString` / `WindowsGetStringRawBuffer` → local shim | The SDK has no `winstring.h`. See §3.4 |
| `DllGetActivationFactory` → `comp_engine_GetFactory` (`comp_core.c:240`) | The SDK header declares the former with `dllimport`; MSVC rejects the conflicting local definition |
| `gco` initialised to `NULL`, `srcmod` recorded per resolved module (`wxrclasses.inc:243`) | MSVC C4703 "may be used uninitialized" — a **latent upstream bug** that MinGW's `-Wall` does not catch (it lacks `-Wmaybe-uninitialized`) |

### 3.2.1 Defect #3 — `comp_light.c` truncated every `HRESULT` (silent, MSVC-only)

`src/dcomp/src/comp_light.c` calls `WindowsCreateString(...)` but includes **no** header that
declares it. It includes only `windows.h`, `inspectable.h` and `stddef.h`; `comp_base.h` (which
does `#include <winstring.h>`) is **not** included by this translation unit.

Under GCC/MinGW this is an ordinary implicit declaration: the return value is truncated to `int`
— but the function genuinely returns `HRESULT`, and MinGW's `winstring.h` shim is not visible
here either, so the same truncation existed upstream and was simply never noticed.

Under MSVC it is **error C4013** (`'function': unspecified C language; assuming extern returning
int`), and the truncation is now a *correctness* bug rather than a latent one:

```c
E_OUTOFMEMORY = 0x8007000E   // 32-bit
   truncated to int on x64 → 0x7000E   // POSITIVE → SUCCEEDED() wrongly reports success
```

**Fix** — add the shim header to the translation unit:

```c
#include "winstring.h"   /* quotes: resolves to src/dcomp/src/winstring.h, not the SDK's */
```

The quoted form is deliberate: MSVC searches the **including file's directory first**, so
`"winstring.h"` picks up `src/dcomp/src/winstring.h` (our shim, declaring `HRESULT`/`UINT32`/
`PCWSTR` with a wide `LPCWSTR` parameter), whereas `<winstring.h>` would resolve to the SDK's
`$(WindowsSDK_IncludeDir)\winrt\winstring.h` (which is on the include path, declares
`WindowsCreateString` with a **narrow** `PCNZWCH`, and has a different signature). Verified with
`cl /showIncludes`.

> This is the reason `comp_light.c` compiles cleanly against the shim but would **fail to link
> correctly** if the include were simply added as `<winstring.h>`.

### 3.2.2 MSVC-only diagnostic quirk — chained assignment of function pointers

`src/dcomp/src/dcomp_hstring.c` initialised four distinct function-pointer globals with a single
chained assignment:

```c
g_create = g_delete = g_len = g_raw = NULL;   /* C4113 / C4047 / C4057 under MSVC */
```

MSVC's overload resolution for `operator=` compares all four *different* function-pointer types
against each other and reports the mismatch confusingly (it names the wrong pair). GCC/MinGW
accept the chain silently, so this is **MSVC-only noise, not a defect** — but it is noisy enough
to be worth removing.

**Fix** — split into four separate assignments, and cast `GetProcAddress`'s `FARPROC` through
`void *`. The file now compiles **completely clean at `/W4`**.

### 3.2.3 Warning triage

A clean `Rebuild` produces **0 errors and 74 warnings**. Two of the original warnings were
**real bugs** and are fixed; the rest are upstream style that is deliberately preserved.

**Fixed (were real bugs):**

| Code | Where | Bug |
|---|---|---|
| C4013 + C4312 (×2 each) | `src/launcher/wxrlaunch.inc` | `malloc`/`free` used with **no `<stdlib.h>`** on the broker path (`wxrsvc.c` -> `wxrbroker.inc` -> `wxrlaunch.inc`). MSVC assumed `malloc` returns `int`, so on x64 the 64-bit pointer was **truncated to 32 bits** - a garbage pointer handed to `free()`. Fixed by making the `.inc` self-contained. |
| C4005 | `src/dcomp/src/dcomp_visual.c` | macro `RC` was defined **twice with different meanings** (`HRClip` at L78, `InsetClip` at L378). The second shadowed the first; uses were in disjoint regions so nothing was broken, but any new use after L378 would have silently got the wrong cast. The second is now `IRC`. |

Also removed: 3 x C4101 (dead locals in `wxrrun.c` / `wxr.c`), and a genuine heap overflow in
the `PATH` composition at `wxrlaunch.inc` L86-87 (the buffer was 8 bytes short when `PATH`
was empty).

**Left as-is (upstream style, benign):**

| Code | x | Where | Why it stays |
|---|---|---|---|
| C4273 | 62 | `wxrapisets.inc`, `wxrgdk.inc`, `wxrntdll.inc` | `__declspec(dllexport)` stubs whose local signature intentionally differs from the SDK header. `dumpbin /imports` confirms none of them is statically imported - all resolve via `GetProcAddress`, so the local signature is the one that counts. |
| C4028 | 8 | same layer files | same class of thing. |
| C4090 | 1 | `wxrshell.inc` L571 | `memcpy` of a `const void *const[]` array; the `const` decays away, nothing is written. |
| C4026 | 1 | `wxrapisets.inc` L156 | `PKGSTUB` expands to `LONG WINAPI name(void)`; `(void)` is a valid empty parameter list in C. |
| C4018 | 1 | `wxrpri.inc` L157 | `sec` comes from `u16()` (0-65535) and is never negative. |
| C4244 | 1 | `comp_eval.c` L411 | boolean `int` result stored into a `float`. |

> The full analysis is in `hallazgos.md` section 7-bis.


### 3.2.4 Type-consistency fix — the built-in HSTRING functions vs. the layer's `HS`

MSVC reported `C4113` in `src/layer/wxrwin8.inc:200`:

```
'HRESULT (__cdecl *)(LPCWSTR,UINT32,HSTRING *)' es distinto en las listas de
parámetros de 'PWCS'
```

The cause: the layer addresses HSTRINGs through the untyped `HS` alias (`void *`), because the
**exported** `WindowsTrimStringStart` / `WindowsTrimStringEnd` have a `void *`-based ABI that
must not change. But the built-in fallback (`src/layer/wxr_hstring.c`) declared its parameters
with the **typed** `HSTRING *` from the SDK's `<hstring.h>`. The two are ABI-identical (an
HSTRING is an opaque handle pointer), so this was **not** a runtime bug — but the compiler was
correctly pointing out that the function pointer was being reinterpreted rather than matched.

**Fix** — make the built-in functions use the same untyped spelling, so assigning them to
`PWCS` / `PGRB` / `PWDS` is an *exact* type match that the compiler verifies:

```c
/* wxr_hstring.h */
HRESULT WINAPI wxr_hs_builtin_create(LPCWSTR src, UINT32 len, void **out);
HRESULT WINAPI wxr_hs_builtin_delete(void *s);
UINT32  WINAPI wxr_hs_builtin_len(void *s);
PCWSTR  WINAPI wxr_hs_builtin_raw(void *s, UINT32 *len);
```

The public export ABI is **unchanged** — `WindowsTrimStringStart` / `WindowsTrimStringEnd` still
take `HS` / `HS *`, exactly as in the upstream build (verified with `dumpbin /exports`).

### 3.3 Export surface: MSVC vs. MinGW

MinGW's `gcc -shared` **auto-exports every external symbol**; the `.def` file only *adds*
forwarders on top. MSVC has no equivalent, so the export set comes from
`__declspec(dllexport)` plus the `.def` file.

Consequences:

* **`wxrsys.dll`**: canonical 445 exports → MSVC **451**. **Nothing is lost** (0 missing).
  The 6 extras are:
  * `WindowsCreateString`, `WindowsGetStringRawBuffer`, `WindowsGetStringLen` — the Win7
	HSTRING fix (§4).
  * `WxrCreateFileW`, `WxrGetModuleHandleW`, `WxrLoadLibraryExW` — the renamed
	implementations. The **original Win32 names are still exported** (`CreateFileW` @72,
	`GetModuleHandleW` @157, `LoadLibraryExW` @244 — identical ordinals to the canonical
	build) and each name pair shares one RVA.
* **`dcomp.dll`**: **identical** to the canonical build — same 21 named exports, same
  ordinal→name mapping (base 1017; 3001/3002/3003/3004/3006 present), same 23 `NONAME`
  ordinals.
* All other binaries: identical export sets (the executables export nothing).

**Ordinal numbering.** MinGW assigns ordinals sequentially in alphabetical export order, so
inserting 6 exports shifts the ordinals of alphabetically-later symbols. Every ordinal that
matters is preserved exactly:

| Symbol | Canonical | MSVC |
|---|---|---|
| `CreateFileW` | 72 | 72 |
| `CreateWindowExW` | 85 | 85 |
| `DllCanUnloadNow` | 108 | 108 |
| `DllGetClassObject` | 109 | 109 |
| `GetModuleHandleW` | 157 | 157 |
| `GetProcAddress` | 184 | 184 |
| `LoadLibraryExW` | 244 | 244 |

`WxrUnimpl` / `WxrUnimplC` shift (448→454, 449→455) because they sort after the new
exports. This is harmless: `src/layer/wxrldr.inc:97` fetches `WxrUnimpl` with
`GetProcAddress(g_wxr_self, "WxrUnimpl")`, i.e. **by name**.

### 3.4 `winstring.h` shim

The Windows SDK has **no `winstring.h`**. `src/dcomp/src/comp_base.h` includes it, so
`src/dcomp/src/winstring.h` provides a local shim:

```c
#include <hstring.h>   /* HSTRING, HSTRING_HEADER, HSTRING_BUFFER */
```

The SDK's `winrt` folder is **not** on `cl`'s default include path, so every project that needs
it adds:

```xml
<AdditionalIncludeDirectories>$(WindowsSDK_IncludeDir)\winrt;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>
```

Note `#include <winrt/hstring.h>` does **not** resolve — use `<hstring.h>` with the extra
include directory.

### 3.5 MASM: the 147-thunk block

`src/layer/wxrdx.inc` needs a table of 147 machine-code thunks. The original used GNU inline
assembly. **MASM has no `FOR` loop and no iteration counter in `REPT`** (only the `IRP`/`IRPC`
text macros), so the block is a **generated `.asm` file committed as source**:

* `src/layer/wxrsys_asm.asm` — 147 thunks (`dxfwd_0` … `dxfwd_146`) + the `dxfwd_tab` pointer
  array, plus `PUBLIC WxrUnimpl`.
* The C side declares `WxrUnimplC` and `dxfwd_tab` with C linkage (MASM x64 does not
  decorate symbols).

Two MSBuild details are required for MASM to run at all:

```xml
<Import Project="$(VCTargetsPath)\BuildCustomizations\masm.props" />
<Import Project="$(VCTargetsPath)\BuildCustomizations\masm.targets" />
```

**Both** are needed. `masm.props` supplies `ObjectFileName` and the `CommandLineTemplate`
(`ml64.exe /c … /Ta[Inputs]`) plus the `MASMBeforeTargets`/`MASMAfterTargets` hooks;
`masm.targets` supplies the `_MASM` target and `ComputeMASMOutput`. Without `masm.props` the
`MASM` item has an empty `ObjectFileName` and `masm.targets` **silently drops it** — the build
succeeds and then fails at link time with `LNK2001 WxrUnimpl unresolved`.

**Verified byte-identical to the GNU original** (`dumpbin /disasm`):

| Thunk | GNU | MASM |
|---|---|---|
| `dxfwd_0` | `48 8b 49 08 / 48 8b 01 / ff 20` | `48 8B 49 08 / 48 8B 01 / FF 20` ✓ |
| `dxfwd_1` | `ff 60 08` | `FF 60 08` ✓ |
| `dxfwd_2` | `ff 60 10` | `FF 60 10` ✓ |
| `WxrUnimpl` | `push rcx / push rdx / push r8 / push r9 / sub $40,%rsp / mov %r11,%rcx / call … / add $40,%rsp / pop r9 / pop r8 / pop rdx / pop rcx / ret` | `51 / 52 / 41 50 / 41 51 / 48 83 EC 28 / 49 8B CB / call / 48 83 C4 28 / 41 59 / 41 58 / 5A / 59 / C3` ✓ |

`WxrUnimpl` appears **exactly once** in the export table.

### 3.6 `ModuleDefinitionFile`

The three DLL projects must set:

```xml
<Link>
  <ModuleDefinitionFile>…\wxrsys.def</ModuleDefinitionFile>
</Link>
```

Without it the linker never sees the `.def`, produces only a `.exp`/`.lib`, and **no DLL at
all** — and the `.def` forwarders (`rpcrt4.*`, `shell32.SHGetKnownFolderPath`) are lost.

Because MSVC resolves a `.def` forwarder as an extern it must satisfy, the forwarded DLL's
import library must also be linked:

```xml
<AdditionalDependencies>rpcrt4.lib;shell32.lib;…</AdditionalDependencies>
```

Otherwise: `LNK2001 unresolved external symbol`.

### 3.7 Generated code is committed

`src/rtstub` needs `rt_gen.c`. It is **committed as source** at `src/rtstub/gen/rt_gen.c`
(generated once with the upstream `gen_rtstub.py`). **The build never invokes Python.**

---

## 4. Windows 7 audit

Two upstream defects make the canonical MinGW build unusable on Windows 7 SP1. Both are fixed
here.

### Defect #1 — `dcomp.dll` statically imports a Win8-only API set

> This defect was found and fixed during the **MSVC port**. It exists in the upstream MinGW
> build as well: `dumpbin /imports out\dcomp\dcomp.dll` on the canonical build lists
> `api-ms-win-core-winrt-string-l1-1-0.dll`, which does not exist on Windows 7 SP1 — the DLL
> fails to load with `ERROR_PROC_NOT_FOUND` (127). The rebuilt `dcomp.dll` is api-set free.

The canonical `dcomp.dll` has this import table:

```
d2d1.dll  d3d11.dll  KERNEL32.dll  msvcrt.dll  ole32.dll  USER32.dll
api-ms-win-core-winrt-string-l1-1-0.dll   <-- Win8 only
```

`api-ms-win-core-winrt-string-l1-1-0.dll` **does not exist on Windows 7 SP1**, so the DLL
fails to load with error **127** before a single instruction runs. `dcomp` calls
`WindowsCreateString` (×15), `WindowsDeleteString` (×10) and `WindowsGetStringRawBuffer` (×15).

**Fix.** `src/dcomp/src/dcomp_hstring.c` resolves those three functions **at runtime**, in this
order:

1. `wxrsys.dll` — the WXR layer (works on Win7 now that it exports them),
2. `kxcom.dll` — VxKex's Win7 `combase` replacement,
3. `combase.dll` — the real provider (Win8+),
4. `api-ms-win-core-winrt-string-l1-1-0.dll` — the API set (Win8+),
5. **built-in fallback** — a self-contained implementation.

The built-in fallback is **required**: `kxcom.dll` ships with **VxKex**, not with WXR, so a
bare Win7 with no VxKex must still work. It uses the layout confirmed by three independent
implementations (Microsoft `combase`, Wine's `dlls/combase/string.c`, and VxKex's
`KxCom/winrt.c`), and by the SDK header itself (`sizeof(HSTRING_HEADER) == 24` on x64):

```c
typedef struct { UINT32 flags; UINT32 length; UINT32 pad; UINT32 pad;
				 const WCHAR *str; } HSTRING_HEADER;   /* 24 bytes on x64 */
typedef struct { HSTRING_HEADER Header; volatile LONG RefCount; WCHAR Data[1]; } HSTRING_ALLOCATED;
```

i.e. a single heap block: a 24-byte header, a refcount, and the inline buffer.

**The real provider is always preferred, the built-in is last.** On Win10 the behaviour is
byte-for-byte identical to the canonical build, because `combase.dll` is found first and the
HSTRINGs `dcomp` produces are therefore the *real* ones, consumable by XAML, `wxrsys` and
`rtstub`.

The built-in implementation has **internal linkage** and is **not** exported, so
`dcomp.def`'s 44 exports are unchanged.

**Verified:** `dumpbin /dependents out\dcomp\dcomp.dll` lists only `d3d11.dll`, `d2d1.dll`,
`ole32.dll`, `USER32.dll`, `KERNEL32.dll` — **no `api-ms-win-*`**.

### Defect #2 — the WinRT string subsystem was dead on Win7

> This defect was found and fixed during the **MSVC port**. It exists in the upstream MinGW
> build as well, and is the reason the original WXR could not load its own `dcomp.dll` on
> Windows 7.

`wxrsys.dll` did **not** export `WindowsCreateString`, `WindowsGetStringRawBuffer` or
`WindowsGetStringLen` — it only implemented `WindowsDuplicateString`, `WindowsIsStringEmpty` and
`WindowsConcatString`. Meanwhile `hs_init()` (`src/layer/wxrwin8.inc`) and `rt_winrt_fn()`
(`src/rtstub/src/rt_core.c`) only looked at `combase.dll` and the API set. On Win7 there is
no `combase.dll` and no API set, so **every HSTRING call failed** — even though a complete
implementation was sitting right there in `kxcom.dll`.

Note that the layer *already* referenced `kxcom.dll` in `wxrpump.inc:96`, `wxrwin8.inc:164,167`,
`wxrmisc.inc:161` and `wxrgetproc.inc:25`, so the intent was always "on Win7, `kxcom.dll`
stands in for `combase.dll`".

**Fix.**

1. `hs_init()` now searches **combase → api set → kxcom → built-in**.
2. `rt_winrt_fn()` now includes `kxcom.dll` in its module list.
3. `wxrsys.dll` now **exports** `WindowsCreateString`, `WindowsGetStringRawBuffer` and
   `WindowsGetStringLen`, implemented as thin runtime-resolving wrappers (exactly like the
   existing `WindowsDuplicateString` / `WindowsIsStringEmpty` / `WindowsConcatString` in
   `src/layer/wxrcompat.inc`).

**Export-count delta:** `wxrsys.dll` 48 → 51 exports in the `.def` (48 → 51 as named in the
def file; 445 → 451 in the final binary, the difference being the 3 `Wxr*` aliases from §3.3).

`WindowsDuplicateString` deliberately keeps **copy** semantics (it allocates a new string
rather than sharing a refcount) — VxKex's shared implementation caused a use-after-free when the
result was handed to XAML.

### Audit result

`dumpbin /imports` on all **11 shipped binaries** in `out\release\`
(`wxr.exe`, `wxrrun.exe`, `wxrstub.dll`, `wxrsvc.exe`, `wxruninstall.exe`, `wxrsetup.exe`,
`libwim-15.dll`, `WxrInstaller.exe`, `layer\wxrsys.dll`, `layer\dcomp.dll`, `msa\wxrsignin.exe`):
**no `api-ms-win-*` and no `ext-ms-win-*` imports anywhere.** The canonical MinGW build has
exactly one offender (`api-ms-win-core-winrt-string-l1-1-0.dll` in `dcomp.dll`).

All binaries are `machine (x64)` with **subsystem version 6.00** (Vista/Win7).

### Ordinal-safety proof

`wxrsys.dll`'s export **ordinals** shift when the 6 new exports are inserted (alphabetically,
`WindowsCreateString` etc. land mid-table, pushing the last ~39 names along by a few positions).
This is harmless, because **nothing consumes `wxrsys.dll`'s ordinals**:

* Every `GetProcAddress` call in the tree resolves by **name**, never by ordinal
  (verified: 173 call sites, zero ordinal-based lookups).
* The only `MAKEINTRESOURCE` uses are `shlwapi.dll` ordinal **12** (`SHCreateMemStream`) and
  **471** (`PathCreateFromUrlW`) — stable Win7 ordinals in a system DLL, not ours — plus
  `FindResourceW` **resource IDs**, which are not export ordinals.
* `src/layer/wxrldr.inc` resolves host-DLL exports either through the `ordmap\*.txt` tables
  (which describe the **Win10 ISO's own** DLLs) or through the host's own export directory.
  `wxrsys.def` assigns **no explicit ordinals**, and there is no `wxrsys.txt` ordmap, so our
  MSVC-assigned ordinals are never consumed.
* `dcomp.dll`'s export table is **byte-identical** to the original anyway (21 names, same
  ordinals 1018–1037 and 3001–3006), so the override DLL is fully interchangeable.

---

## 5. Testing on Windows 7

1. Build `Retail|x64` (shipping configuration — `WXR_RETAIL` disables the layer's diagnostic
   logging).
2. Take `out\release\` (or `out\release.zip`) — this is the layout a user downloads:
   `WxrInstaller.exe` (+ `.config`), `wxrsetup.exe`, `libwim-15.dll`, `data\`, `licenses\`,
   `layer\` (with `override\dcomp.dll` and the 31 `ordmap\*.txt` tables), `msa\`.
3. Copy the whole tree to the Win7 SP1 x64 machine.
4. Run `WxrInstaller.exe` — it requires administrator (`app.manifest` sets
   `requestedExecutionLevel level="requireAdministrator"`) and is a .NET Framework 3.5 WinForms
   app (`CLR v2.0.50727`, with a `supportedRuntime` of `v2.0.50727` and `v4.0`).
5. Verify the layer loaded: `out\tools\symq.exe` and `out\tools\symname.exe` query the layer's
   symbol table; `out\tools\exprcheck.exe` evaluates expressions against it.

### The ISO build gate (fixed in Phase 1)

The gate used to compare the build as a **literal string** (`!wcscmp(b, L"19041")`), so every
image other than exactly build 19041 x64 was rejected with:

```
build X is not a 64-bit Windows 10 version 2004-22H2 image (build 19041.x)
```

That message was also factually wrong (22000/22621/22631 are build 19045; 26300 is Windows 11
25H2), and the rejection could not be worked around from the GUI, because `--any-build` is
only added when `anybuild=1` — a flag that was only written in the branch the invalid build
could never reach.

The gate is now a numeric **build-tier** model shared by all three checks
(`wxrsetup.c` L423-464, `build_num()` / `build_tier()` / `build_label()`):

| Tier | Condition | Result |
|---|---|---|
| 2 | The build is listed in `data\isos.txt` | **Supported**, no warnings |
| 1 | `build >= 19041` **and** architecture is `x64` | **Warning**, and `anybuild=1` is written — the GUI then adds `--any-build` on its own |
| 0 | Anything else (older build, x86, ARM, unparseable) | **Hard error** |

So a Windows 11 25H2 image (**26300.9457**) is now accepted with a warning, and the GUI
proceeds without the user needing to know about `--any-build`. `--any-build` remains
available to override tier 0 as well.

`data\isos.txt` now documents the two-tier policy: entries listed there are **tested**;
unlisted-but-conforming builds are accepted with a warning.

`src\wxrpkg\src\wxrpkg.c` L280-297 also replaced a single `bn == 19041 ? 19045 : bn` special
case with a proper build → product-version table, so the reported `g_osver` is the image's real
product version (19041–19044 → 19045; 22000/22621/22631/26100/26300 → themselves) and the
`os_min` package check compares against the right value.

`src\layer\wxrclasses.inc` L167-223 additionally replaced its **per-build RVA byte tables**
with structural *feature detects*, so the `CShellItem` vtable patch and the apartment-check
patch now apply on modern images instead of being silently skipped (see `hallazgos.md` §7.4).

### Known caveats

* **The .NET Framework 3.5 *targeting pack* is not installed** on this machine (only the
  v4.0+ reference assemblies are present). The installer still builds — MSBuild falls back to
  the in-box `C:\Windows\Microsoft.NET\Framework\v3.5` runtime assemblies — and the produced
  executable is a genuine CLR `v2.0.50727` image. However, **installing the .NET 3.5 targeting
  pack is recommended** for a reproducible build on other machines.
* `out\tools\dbghelp.dll` is the **Win10** `dbghelp.dll` (Win7's 6.1 misreads newer PDBs);
  `libwim-15.dll` is the MinGW-built wimlib and is used as-is.
* `src/wxrstub/gen/rt_gen.c` is committed generated output. If the upstream generator changes,
  regenerate it once with the upstream `gen_rtstub.py` and commit the result — the MSBuild
  build itself never runs Python.

---

## 6. Verification performed

All comparisons are against the canonical MinGW build in `..\wxrFork\out\`.

| Check | Result |
|---|---|
| `dumpbin /exports` - all 13 binaries | **0 missing exports** in every binary |
| `dumpbin /exports` - `dcomp.dll` | 21 named exports, **identical names and ordinals** (1018-1037, 3001-3006) |
| `dumpbin /exports` - `wxrstub.dll` | 2 named exports, **identical** |
| `dumpbin /exports` - `wxrsys.dll` | 451 vs 445; **LOST: none**; extras = 3 WinRT-string + 3 `Wxr*` aliases |
| `dumpbin /imports` - 11 shipped binaries | **no `api-ms-win-*` / `ext-ms-win-*`** (canonical `dcomp.dll` has one) |
| `dumpbin /headers` - all 13 | `machine (x64)`, subsystem version 6.00 |
| `dumpbin /disasm` - `wxrsys.dll` | `dxfwd_0/1/2` and `WxrUnimpl` **byte-identical** to the GNU original |
| `dumpbin /exports` - `WxrUnimpl` | appears **exactly once** |
| `cl /W4` - `dcomp_hstring.c` | **0 warnings** (after the chained-assignment split) |
| `cl /W4` - `wxrwin8.inc` / `wxr_hstring.c` | **0 warnings** (after the `HS` type-consistency fix) |
| Ordinal-safety audit | 173 `GetProcAddress` sites, **all by name**; zero ordinal lookups |
| Full solution build `Retail|x64` | **exit 0**, 0 errors, **74 warnings** (all triaged in 3.2.3), 57 release files, ZIP written |
| Full solution build `Release|x64` | **exit 0**, 0 errors, 74 warnings, 57 release files, ZIP written |
| Full solution build `Debug|x64` | **exit 0**, 0 errors, 74 warnings, 57 release files, ZIP written |
| **Build Solution produces the ZIP** | `out\release.zip` regenerated by the solution build itself - no separate step |
| `out\release\` after a wiped-`out` clean build | **57 files** (verified: `layer\data\wu_sync_request.xml` is a file, not a directory) |
| `out\release.zip` after a wiped-`out` clean build | 57 entries, **0 `.pdb`**, ~1.9 MB |
| Standalone single-project build | `src\dcomp\dcomp.vcxproj` alone -> only `out\dcomp\dcomp.dll`, **no** stray output under `src\` |
| `$(SolutionDir)` audit | **0 occurrences** anywhere in the tree (only in the explanatory comment inside `Directory.Build.props`) |
| Build-tier logic (unit harness) | 12/12 cases pass: 26300.9457, 19041, 19045, 22000, 26100 -> tier 1; 18362, 10240, x86, arm64, empty, `?` -> tier 0 |
| Build -> product-version table (unit harness) | 7/7 cases pass: 19041->19045, 22000/22621/22631/26100/26300 -> themselves |
| Full solution rebuild `Release|x64` (Phase 1) | **exit 0**, 0 errors |
| Full solution rebuild `Debug|x64` (Phase 1) | **exit 0**, 0 errors |
| Full solution rebuild `Retail|x64` (Phase 1) | **exit 0**, 0 errors |
| Export surface after Phase 1 | `dcomp.dll` 21 named / 43 total, ordinals identical to the MinGW original; `wxrstub.dll` 2/2; `wxrsys.dll` 461 ref vs 467, **LOST: none**, 6 intentional additions |
| `out\release\` after Phase 1 | **57 files**, **0 `.pdb`** |
| `out\release.zip` after Phase 1 | 57 entries, **0 `.pdb`** |
| Stray outputs under `src\` and the solution root | **none** beyond the normal `src\<proj>\x64\<cfg>\` intermediates (all covered by `.gitignore`) |
| **End-to-end `wxrsetup inspect`** against synthetic WIM images | 26300.9457 x64 -> exit **0**, `DATA anybuild 1` + `WARN`; 22621.4169 x64 -> exit **0** + `WARN`; 19041.3803 x64 -> exit **0**, `OK` (tested tier), no `anybuild`; 18362.1 x64 -> exit **1**, `[FAIL]`; 19041 x86 -> exit **1**, `[FAIL]` |
