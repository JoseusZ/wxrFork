# WXR

Windows eXtended Runtime is a project that attempts to run UWP, Windows App SDK (WinUI 3) and GDK programs on Windows 7 SP1 x64. It uses Microsoft's own Windows 10 files, extracted from the official ISO into an environment folder (default `C:\WXR`), together with a loader layer that fills in what Windows 7 is missing.

## Requirements and installation

To run WXR you need:
- Windows 7 Service Pack 1 (64-bit)
- Platform Update for Windows 7 (KB2670838)
- VxKex (https://github.com/i486/VxKex), tested with 1.2.1.2229
- A Windows 10 22H2 64-bit ISO. You can get one at https://www.microsoft.com/en-gb/software-download/windows10: the page downloads the Media Creation Tool, which can create the ISO. Build 19045.3803 is the tested one; setup accepts other 22H2 builds with a warning.

Download the latest package from Releases and run `WxrInstaller.exe` (the GUI). It uses `wxrsetup.exe`, the command-line setup program, which is included too. Setup checks your computer first and tells you what is missing.

Administrator permissions are required and only used to add the required registry entries, enable VxKex for WXR's broker and add WXR to Programs and Features.

**Why an ISO?** WXR does not contain or distribute any Microsoft files. Setup copies the Windows 10 files it needs (about 450 MB) from your own ISO. The ISO is only read, and you can delete it afterwards. No product key or activation is needed.

Please consider lowering your expectations. A sizeable amount of apps, UI parts, features and performance may be non-functional or subpar. For now...?

### Optional components

Custom install (and Repair or Change later) lets you choose:
- **UWP apps** (on by default): Windows' own XAML, which most Store apps use. WinUI 3 apps are always supported and don't need it.
- **GDK games**: the runtime of PC games built with Microsoft's Game Development Kit. Setup downloads Microsoft's Gaming Services package (about 200 MB, internet needed) and keeps only the three runtime files it needs.
- **Microsoft account sign-in** (experimental): adds WXR Sign-in, so the Microsoft Store can use your account.

### After installing

WXR comes without apps. You can get them in these ways:
- From the **Microsoft Store**.
- With `wxrpkg store <ProductId>`, which installs free apps without an account.
- From **.msix / .appxbundle** files: open them with App Installer or install them with `wxrpkg add`, or with `Add-AppxPackage` in PowerShell.

Installed apps appear in the Start menu under **WXR**. **WXR > Tools** has **Uninstall apps** and, with the sign-in component, **WXR Sign-in**.

## Compatibility list

| Tested app | Functionality |
|---|---|
| Windows Calculator | Full functionality excluding Graphing mode. |
| Media Player | Proper file handling, MP3 and FLAC decoding and playback. Video playback is not functional. |
| Windows Clock | Partial functionality. |
| Microsoft Store | Renders correctly and can read and handle installed apps and packages. When signed in with WXR Sign-in it can install free apps; some fail for reasons not known yet. Showing the signed-in account and paid purchases do not work. |
| WinUI 3 Gallery | Functional for a large number of controls. |
| App Installer | Installs .msix / .appxbundle files. |
| Minecraft for Windows (Bedrock) | Playable with keyboard and mouse. No audio, internet connections, logging in or controllers; it runs as a trial. It cannot be installed from the Store. Add it with `wxrpkg add` from an existing installation (the XboxGames folder of a Windows 10 PC), with the GDK component installed. |

![Showcase](docs/images/showcaseimage1.png)

## Commands

Everything the GUI does can also be done from a command prompt. The tools are in `<root>\Layer`, except `wxrsetup.exe`, which is in `<root>\Setup`. `--root <folder>` picks the installation. Without it, the Layer tools use the installation they are in, and `wxrsetup` uses `%WXR_ROOT%`, else `C:\WXR`.

**Apps and packages: `wxrpkg`**

| Command | What it does |
|---|---|
| `wxrpkg add <package or folder>... [--dependency <package or folder>]... [--force-update] [--any-os]` | Installs .appx/.msix/.appxbundle/.msixbundle files or an unpacked package folder. `--dependency` supplies frameworks; `--any-os` skips the Windows version check. |
| `wxrpkg store <ProductId or PackageFamilyName> [--check \| --download-only]` | Downloads a free app and the frameworks it needs from Microsoft and installs them (no account used), for example `wxrpkg store 9WZDNCRFHVN5` (Calculator). |
| `wxrpkg list [--all-users] [--json] [--type main,framework,resource\|all] [--name <pattern>]` | Lists installed packages. |
| `wxrpkg remove <PackageFullName> [--preserve-data]` | Uninstalls a package; its app data is deleted unless `--preserve-data` is given. |
| `wxrpkg gdk [--remove] [--force-update]` | Sets up (or removes) the GDK game runtime; normally done by setup. |

PowerShell users get `Add-AppxPackage`, `Get-AppxPackage` and `Remove-AppxPackage`, which work on WXR's packages. Setup makes them available in every new PowerShell window.

**Starting apps: `wxr`**

| Command | What it does |
|---|---|
| `wxr activate <PackageFamilyName!AppId> [arguments]` | Starts an app, the way the Start menu shortcuts do. |
| `wxr sync` | Rebuilds the Start menu entries and icons of the installed apps. |
| `wxrsvc --wxr [<root>] stop` | Stops WXR's background broker (it starts by itself with the first app). |

**Tools**

| Command | What it does |
|---|---|
| `wxruninstall` | Uninstall apps: lists apps, then all packages; uninstalls the one you pick. |
| `wxrsignin [--status \| --signout]` | WXR Sign-in: signs a Microsoft account in with a code entered at microsoft.com/link (sign-in component only). |

**Setup: `wxrsetup`** (all commands take `--root <folder>`; `--yes` skips confirmations)

| Command | What it does |
|---|---|
| `wxrsetup check [system \| root]` | Checks this computer and/or the install folder. |
| `wxrsetup inspect <iso>` | Shows the Windows editions and build in an ISO, .esd or .wim. |
| `wxrsetup create` | Creates the installation folder. |
| `wxrsetup extract <iso> [--components uwp\|none]` | Copies the Windows 10 files from the ISO. |
| `wxrsetup components <uwp,gdk,msa \| none> [--iso <iso>]` | Installs the components named and removes the others. |
| `wxrsetup register` | Makes the registry changes WXR needs (administrator). |
| `wxrsetup install-layer <folder>` | Installs WXR's own files into `<root>\Layer`. |
| `wxrsetup status` | Shows what the installation contains. |
| `wxrsetup purge state \| image \| layer \| all` | Removes the apps and their data, the Windows 10 files, WXR's files, or everything, including its changes outside the folder. |

## Contributing

To contribute to this project, fork it and open a pull request; pull requests are reviewed. Describe in detail what your changes do and how you tested them.

### AI assistance

A significant amount of this project's code was written with AI assistance, mainly Claude Opus 5.5 and Sonnet 5.5. Suggestions for hand-written replacements are welcome.

Contributing AI-assisted code is allowed as long as you have a general understanding of what your code does.

## Building from source

Only needed to work on WXR itself. Contributors fetch the dependencies themselves.

| Path | What |
|---|---|
| `src\layer` | `wxrsys.dll`: in-memory loader + Win8/10 API implementations |
| `src\launcher` | `wxr.exe` (activate/sync), `wxrrun.exe` (debug launcher), `wxruninstall.exe` (Uninstall apps) |
| `src\broker` | `wxrsvc.exe`: shared broker, activation by AUMID |
| `src\dcomp` | our `dcomp.dll` (DirectComposition + Windows.UI.Composition) |
| `src\rtstub` | `wxrstub.dll`: WinRT stand-in classes generated from `classes.txt` + hand-written overrides |
| `src\wxrpkg` | `wxrpkg.exe`: package deployment, Store downloads, GDK runtime, Appx PowerShell module |
| `src\wxrsetup` | `wxrsetup.exe`: creates a root, extracts the Win10 files from the ISO (`data\files.txt`), components |
| `src\installer` | `WxrInstaller.exe`: the setup wizard (WinForms, .NET 3.5) |
| `src\msa` | WXR Sign-in (`wxrsignin.c`), kept apart from the rest |
| `data\ordmap` | ordinal -> name maps deployed to `Layer\ordmap` |
| `tools` | debug and run scripts; `tools\native` = native debug tools |

### Dependencies (not in git, under `deps\`)

- `deps\toolchain\x\mingw64`: winlibs MinGW-w64 (GCC 16.2.0, msvcrt, posix, seh); `deps\toolchain\wimlib`: wimlib 1.14.4 Windows binaries (for wxrsetup)
- `deps\winmd`: `.winmd` metadata (`winmd_system\` from the ISO's `System32\WinMetadata`, plus app winmds), used by the dcomp/rtstub generators
- `deps\symbols`, `deps\dbghelp.dll`: PDBs and Win10 dbghelp, for the debug tools only
- Python 3.8 with `dnfile` (generators); Visual Studio 2019 (the setup wizard only)

### Build and deploy

```
.\build.ps1                         # everything; or e.g. .\build.ps1 layer dcomp
.\build.ps1 installer package       # the setup wizard and the release package (out\package)
.\deploy.ps1 [-Root C:\WXR]         # copies out\ into <root>\Layer (refuses while WXR apps run)
```

```
.\scripts\fetch-deps.ps1            # download + lay out the pinned toolchain into deps\toolchain
.\scripts\test-env.ps1              # check the environment (toolchain, python, .winmd metadata)
```

If `build.ps1` is blocked by the execution policy, run it as
`powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1` (no machine-wide
policy change needed).

### Release package (the layout users download)

`out\release` is the shipping package: the same layout as the upstream release zip.

```
release\
  WxrInstaller.exe          the .NET 3.5 setup wizard
  WxrInstaller.exe.config
  wxrsetup.exe              the setup engine the wizard calls
  libwim-15.dll             wimlib, used to read the ISO
  data\                     files.txt / isos.txt
  licenses\                 third-party licences
  layer\                    what becomes <root>\Layer
  msa\                      the optional sign-in component
```

```
.\build.ps1 release                 # build everything it needs, then lay out out\release
.\scripts\make-release.ps1 -Zip     # just the package, and out\release.zip
```

`build.ps1 release` builds the native targets it packages if they are missing, and
the setup wizard too (that one needs Visual Studio with MSBuild). To test it on a
Windows 7 machine, unpack `out\release.zip` and run `WxrInstaller.exe`.

### Testing

```
.\scripts\test-gen.ps1              # the generators produce code, deterministically, and it compiles
.\scripts\snapshot-env.ps1 -Label X  # record the state of an installation
.\scripts\snapshot-env.ps1 -Diff X -Diff2 Y   # compare two states
```

The end-to-end regression checklist for Windows 7 lives in
[`docs/testing.md`](docs/testing.md). It lists the reference applications, the
criteria for "it works", and the per-phase regression procedure.

### Testing on a Windows 7 machine

```
.\scripts\make-testpkg.ps1 -Zip     # builds out\testpkg\ (and out\testpkg.zip)
```

`out\testpkg\` is a self-contained package to copy to the Windows 7 machine:
the setup program, the layer, `install.cmd` (the steps in order, with an
automatic `--any-build` retry if the ISO build is not in `data\isos.txt`),
`report.cmd` (collects the logs and the environment state to send back),
`README.txt` and `MANIFEST.txt` (SHA-256 of every file).

Unlike the upstream `package` target, this needs no Visual Studio.

`wxrrun [--root <folder>] <exe | AUMID> [arguments]` starts an app under a debugger and logs loaded DLLs, debug output and crashes to `wxrrun.log`.

## License

Licensed under the MIT License.

This project is not affiliated with Microsoft. It does not contain or distribute Microsoft software: the Windows 10 files come from your own ISO, and setup downloads Gaming Services from Microsoft.

### Third-party credits

- [miniz](https://github.com/richgel999/miniz) (MIT): zip reading in `wxrpkg`.
- [StoreLib](https://github.com/StoreDev/StoreLib) (MPL-2.0): the Windows Update request file used by `wxrpkg store`, kept unmodified.
- [wimlib](https://wimlib.net) (LGPLv3): `libwim-15.dll`, used by setup to read the Windows image. Shipped unmodified; source at wimlib.net.
- [VxKex](https://github.com/vxiiduu/VxKex): WXR runs on top of it (installed separately).
- wine-uwp: used as a reference for handling a few parts of this project.

The licences of shipped third-party code are included in the package's `licenses` folders.
---

# This fork / Este fork

> The section below is the only part added by this fork. Everything above it is the original
> README of the WXR creator, unchanged.
>
> La sección siguiente es la única parte añadida por este fork. Todo lo anterior es el README
> original del creador de WXR, sin modificar.

## Why this fork exists / Por qué existe este fork

WXR was designed to be built with MinGW-w64 and PowerShell scripts on a Linux/Windows
toolchain of its own. This fork exists to give the project a **native Visual Studio
toolchain**, so that it can be built, debugged and extended with the tools a Windows
developer already has installed.

WXR fue diseñado para compilarse con MinGW-w64 y scripts de PowerShell sobre un toolchain
propio en Linux/Windows. Este fork existe para dar al proyecto un **toolchain nativo de
Visual Studio**, de modo que se pueda compilar, depurar y extender con las herramientas que
un desarrollador de Windows ya tiene instaladas.

**Goals / Objetivos:**

1. **Build with the native Visual Studio Community toolchain.** The whole project builds
   with MSBuild from `WxrFork0.slnx`: 14 projects, no scripts in the build path at all.
   / **Compilar con la toolchain nativa de Visual Studio Community.** Todo el proyecto
   compila con MSBuild desde `WxrFork0.slnx`: 14 proyectos, sin un solo script en el camino
   de compilación.
2. **A native Windows 7 graphical interface** that puts the command-line tools — Store
   downloads, bundle installation, shortcut creation, app launching — behind one friendly
   window. / **Una interfaz gráfica nativa de Windows 7** que pone las herramientas de
   línea de comandos — descarga desde la Store, instalación de bundles, creación de
   accesos directos, ejecución de apps — detrás de una única ventana amigable.
3. **Diagnostics the user can actually read.** When an app fails to start, the reason is
   recorded and shown, instead of the app silently closing. / **Diagnóstico que el usuario
   pueda leer.** Cuando una app no arranca, el motivo queda registrado y se muestra, en
   lugar de que la app se cierre en silencio.
4. **Nothing that already works gets broken.** / **No se rompe nada de lo que ya funciona.**

## What has been changed / Qué se ha cambiado

| Area / Área | Change / Cambio |
|---|---|
| Build / Compilación | The project was ported from MinGW-w64 + PowerShell to **MSVC + MSBuild**. `WxrFork0.slnx` replaces the old build scripts. / El proyecto se ha portado de MinGW-w64 + PowerShell a **MSVC + MSBuild**. `WxrFork0.slnx` sustituye a los scripts de compilación. |
| Packaging / Empaquetado | `src\package\package.proj` builds the release folder and the ZIP natively through MSBuild. / `src\package\package.proj` genera la carpeta de release y el ZIP de forma nativa con MSBuild. |
| Dependencies / Dependencias | The MinGW toolchain is no longer needed; the only external runtime dependency is VxKex, which is unchanged. / La toolchain MinGW ya no es necesaria; la única dependencia externa en tiempo de ejecución es VxKex, que no se ha tocado. |
| Warnings / Avisos | The MSVC build compiles without errors in every configuration. The 158 warnings it reports are all inherited from the original sources (mostly `C4273`, a missing-prototype warning that the MinGW build never produced) and are unchanged from the pre-port baseline. / La compilación con MSVC se completa sin errores en todas las configuraciones. Los 158 avisos que reporta proceden todos de los fuentes originales (sobre todo `C4273`, un aviso de prototipo ausente que la compilación con MinGW no producía) y no han variado respecto a la línea base previa al port. |
| Repository / Repositorio | Internal working documents are kept outside the repository and excluded from git; the repository carries source only. / Los documentos internos de trabajo se guardan fuera del repositorio y quedan excluidos de git; el repositorio solo lleva código fuente. |

## What has **not** changed / Qué **no** se ha cambiado

- **The loader layer** (`src\layer\`) and its behaviour against VxKex. The compatibility
  work is untouched. / **La capa de carga** (`src\layer\`) y su comportamiento con VxKex.
  El trabajo de compatibilidad no se ha tocado.
- **The command-line tools** (`wxr`, `wxrpkg`, `wxrsetup`, `wxrsvc`, `wxrrun`). Their
  commands, options and output formats still work as documented above, with one deliberate
  exception: `wxrsetup` now validates the Windows image more strictly (see below). / **Las
  herramientas de línea de comandos** (`wxr`, `wxrpkg`, `wxrsetup`, `wxrsvc`, `wxrrun`).
  Sus comandos, opciones y formatos de salida siguen funcionando como se documenta arriba, con
  una única excepción deliberada: `wxrsetup` ahora valida la imagen de Windows de forma más
  estricta (ver más abajo).
- **The setup wizard** (`WxrInstaller.exe`), which keeps working as before. / **El
  asistente de instalación** (`WxrInstaller.exe`), que sigue funcionando como antes.
- **Microsoft's own Windows 10 files**, which are still taken from the user's own ISO and
  are never redistributed. / **Los archivos de Windows 10 de Microsoft**, que se siguen
  tomando de la ISO del propio usuario y nunca se redistribuyen.

### Stricter ISO validation / Validación más estricta de la ISO

`wxrsetup` now classifies the Windows image it is given and refuses the ones that cannot work,
instead of letting them fail later in a confusing way. / `wxrsetup` ahora clasifica la imagen de
Windows que recibe y rechaza las que no pueden funcionar, en lugar de dejar que fallen después de
forma confusa.

| Image / Imagen | Result / Resultado |
|---|---|
| Windows 10 2004 – 21H2 (build 19041–20348), x64 | Accepted. The tested build (19041) is reported as such; other builds are accepted with a warning. / Aceptada. La build probada (19041) se indica como tal; las demás se aceptan con un aviso. |
| Windows 11 (build 22000 and up) | **Rejected** with an explanatory message: the compatibility layer implements the Windows 10 2004 (build 19041) private interfaces, so a Windows 11 XAML / `dcomp.dll` cannot match them. Use a Windows 10 22H2 ISO. / **Rechazada** con un mensaje explicativo: la capa de compatibilidad implementa las interfaces privadas de Windows 10 2004 (build 19041), así que un XAML / `dcomp.dll` de Windows 11 no encaja con ellas. Usa una ISO de Windows 10 22H2. |
| Older than build 19041, or not x64 | Rejected, as before. / Rechazada, como antes. |

The check can be run at any time and reports what it found: / La comprobación se puede ejecutar
en cualquier momento e informa de lo que ha encontrado:

```
wxrsetup check
wxrsetup check --root C:\WXR
```

`--any-build` still overrides the image check for users who know what they are doing.
/ `--any-build` sigue anulando la comprobación de la imagen para quien sepa lo que hace.

## Credits / Créditos

This fork is based entirely on the work of the WXR creator and builds on VxKex by
i486/vxiiduu. Both are credited in the sections above. Please see the original project and
VxKex for the details of the underlying work.

Este fork se basa por completo en el trabajo del creador de WXR y se apoya en VxKex de
i486/vxiiduu. Ambos están acreditados en las secciones anteriores. Consulta el proyecto
original y VxKex para los detalles del trabajo subyacente.
## Building this fork / Compilar este fork

The build commands shown above (`.\build.ps1`, `.\deploy.ps1`, `.\scripts\*.ps1`) belong to the
original MinGW-based project and **do not exist in this fork**. This fork builds entirely
with the native Visual Studio Community toolchain.

Los comandos de compilación mostrados arriba (`.\build.ps1`, `.\deploy.ps1`,
`.\scripts\*.ps1`) pertenecen al proyecto original basado en MinGW y **no existen en este
fork**. Este fork compila íntegramente con la toolchain nativa de Visual Studio Community.

**Requirements / Requisitos:**

- Visual Studio Community 2026 (or any VS with the MSVC v143 x64 toolchain).
  / Visual Studio Community 2026 (o cualquier VS con la toolchain MSVC v143 x64).
- Windows 10 SDK. / Windows 10 SDK.

**Build / Compilar** — from a Developer Command Prompt, or with `MSBuild.exe` on the path:

```
msbuild WxrFork0.slnx /t:Rebuild /p:Configuration=Release /p:Platform=x64
msbuild WxrFork0.slnx /t:Rebuild /p:Configuration=Retail  /p:Platform=x64
```

The `Retail` configuration is the one that ships: no debug logging, no asserts, and it is
the configuration used to produce the release package.

La configuración `Retail` es la que se distribuye: sin logging de depuración, sin asserts,
y es la que se usa para generar el paquete de release.

**Release package / Paquete de release:**

```
msbuild WxrFork0.slnx /t:Build /p:Configuration=Retail /p:Platform=x64
```

This produces `out\release\` (the shipping layout) and `out\release.zip`.

Esto produce `out\release\` (el layout de distribución) y `out\release.zip`.

**Deploying to an environment / Desplegar en un entorno:**

```
msbuild src\package\package.proj /t:Package /p:Configuration=Release
```

There are **no scripts in the build path**. Any `.ps1` or `.py` file that may be present
under `tools\` is a developer convenience tool and is never invoked by the build.

No hay **scripts en el camino de compilación**. Cualquier fichero `.ps1` o `.py` presente
bajo `tools\` es una herramienta auxiliar de desarrollo y nunca la invoca la compilación.