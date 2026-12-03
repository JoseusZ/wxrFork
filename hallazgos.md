# Hallazgos técnicos — WxrFork0

Documento de trabajo del fork. Recoge los hallazgos del analisis del codigo original de
`timedevice/wxr` y de la migracion a Visual Studio / MSVC.

Convencion: `L<n>` es el numero de linea en el fichero indicado.

---

## 1. Que hace WXR

WXR (*Windows eXtended Runtime*) permite ejecutar aplicaciones **UWP / WinUI3 / GDK** sobre
**Windows 7 SP1 x64**.

El problema: esas aplicaciones necesitan binarios de Windows 10 (`combase.dll`,
`Windows.UI.Xaml`, `CoreMessaging.dll`, ...). Windows 7 no los trae y no se pueden
redistribuir libremente.

La solucion de WXR es peculiar y brillante en su simplicity:

1. El usuario extrae la **ISO oficial de Windows 10** en su propia maquina.
2. WXR extrae de esa ISO los DLL del runtime WinRT/WinUI y los instala en una carpeta
   propia, **sin modificar Windows 7**.
3. WXR instala una **capa** (`wxrsys.dll`) junto a la aplicacion, que intercepta la carga
   de DLL y **reenvia** las llamadas a esos binarios de Windows 10.
4. El `combase.dll` de Windows 10 hace el trabajo pesado de la activacion COM/Runtime.

Es decir: WXR **no reimplementa** WinRT. Reutiliza los binarios **reales de Microsoft**,
extraidos de la ISO del propio usuario. De ahi la decision de diseno mas importante:

> **El fork no debe incluir ni redistribuir binarios de Windows 10.**
> El usuario aporta la ISO; el fork solo aporta la maquinaria.

Consecuencia practica: la extraccion de la ISO esta **obligatoriamente** condicionada a que
el usuario tenga el medio de Microsoft's original.

---

## 2. Arquitectura

```
+- aplicacion UWP/WinUI3 ---------------------------------+
|                                                         |
|   carga de DLL -> interceptada por la capa (wxrsys.dll) |
|                        |                                |
|                        +-> binarios Win10 extraidos    |
|                        |   (ISO del usuario, reales)     |
|                        |                                |
|                        +-> combase.dll (Win10)          |
|                            activacion COM/WinRT         |
+---------------------------------------------------------+
```

### Componentes (14 proyectos)

| Componente | Funcion |
|---|---|
| `wxrsys.dll` | **La capa.** Se carga en el espacio de la app, reenvia la resolucion de DLL. |
| `wxrstub.dll` | Stub de arranque: prepara el entorno antes de que entre la capa. |
| `dcomp.dll` | Override de DirectComposition (`layer\override\`). |
| `wxr.exe` | Launcher: ejecuta la app bajo la capa. |
| `wxrrun.exe` | Variante de launcher. |
| `wxrsvc.exe` | Servicio en segundo plano. |
| `wxruninstall.exe` | Instalador/desinstalador de bajo nivel. |
| `wxrpkg.exe` | Constructor del paquete de la capa. |
| `wxrsetup.exe` | Motor de instalacion: extrae la ISO, escribe `layer\`. |
| `wxrsignin.exe` | Componente opcional de sign-in (`msa\`). |
| `exprcheck/symname/symq` | Herramientas de diagnostico de exports. |
| `WxrInstaller.exe` | Asistente .NET Framework 3.5 (WinForms) que invoca `wxrsetup`. |
| `package.proj` | Logica MSBuild de empaquetado -> `out\release\` + `out\release.zip`. |

---

## 3. La seguridad de los ordinales -- el punto mas fragil

WinRT y COM resuelven muchos exports **por ordinal**, no por nombre. Si el ordinal de un
export cambia entre la DLL original y la reimplementada, la llamada resuelve a la funcion
equivocada y falla en tiempo de ejecucion de forma dificil de diagnosticar.

Las mitigaciones en el arbol:

| Pieza | Que hace |
|---|---|
| `src\layer\wxrsys.def` | **No asigna ordinales explicitos.** MSVC asigna ordinales secuenciales. |
| `src\layer\ordmap\*.txt` (31 tablas) | Mapa de ordinales por DLL, usado para el `override` de `dcomp.dll`. |
| `layer\override\dcomp.dll` | Contiene **solo** nuestro `dcomp.dll`. |
| `wxrstub.dll` | Encapsula el arranque. |

**Verificado con `dumpbin /exports`:**

| DLL | Exports upstream | Exports del fork | Perdidos | Anadidos |
|---|---|---|---|---|
| `dcomp.dll` | 21 | 21 | **0** | 0 |
| `wxrstub.dll` | 2 | 2 | **0** | 0 |
| `wxrsys.dll` | 445 | 451 | **0** | 6 |

Los 6 anadidos son **intencionados** (ver seccion 4).

> La tabla de exports de `dcomp.dll` es **byte-identica** a la del original. Es el unico
> componente donde una diferencia de ordinal es fatal, porque el `dcomp.dll` de Windows 10
> lo llama por ordinal desde el `combase.dll`.

---

## 4. Los 6 exports anadidos a `wxrsys.dll`

Son necesarios por el port a MSVC. **No son un error, no los elimines.**

### 4.1 Los forwarders de `wxrsys.def`

MSVC enlaza contra `kernel32.lib` de la SDK 10.0.26100.0, que declara `CreateFileW`,
`GetModuleHandleW`, `LoadLibraryExW`, `CreateWindowExW`, `FindResourceW`, ... con **enlace
fuerte**. La capa necesita **interceptar** esas funciones, asi que el original se renombra a
`Wxr*` (ficheros `src\layer\wxrcompat.inc`, `wxractivation.inc`, `wxrwin8.inc`,
`wxruser.inc`, `wxrsys.c`) y se reexporta con un *forwarder* en `src\layer\wxrsys.def`:

```
GetProcAddress     = WxrGetProcAddress
CreateWindowExW    = WxrCreateWindowExW
CreateFileW        = WxrCreateFileW
GetModuleHandleW   = WxrGetModuleHandleW
LoadLibraryExW     = WxrLoadLibraryExW
CreateFileMappingW = WxrCreateFileMappingW
OpenFileMappingW   = WxrOpenFileMappingW
RegOpenKeyExW      = WxrRegOpenKeyExW
LoadLibraryW       = WxrLoadLibraryW
SetLayeredWindowAttributes = WxrSetLayeredWindowAttributes
CreateUri          = WxrCreateUri
GetDoubleClickTime = WxrGetDoubleClickTime
FindResourceExW    = WxrFindResourceExW
FindResourceW      = WxrFindResourceW
LoadResource       = WxrLoadResource
SizeofResource     = WxrSizeofResource
LoadStringW        = WxrLoadStringW
```

El `.def` tiene **47 forwarders** en total; ademas de los `Wxr*` incluye reenvios a otras
DLL (`CStdStubBuffer_*` -> `rpcrt4`, `CoreUI*` -> `g_*`, `SHGetKnownFolderPath` -> `shell32`).

El nombre publico original sigue exportandose, pero apunta a la version interceptada.
El comentario del `.def` (L35-38) explica el motivo:

> `; win32u.dll and api sets, and redirects image-DLL loads).  MSVC's kernel32.lib defines these`
> `; with strong linkage, so the implementations are named Wxr* and re-exported under the original`
> `; names with these forwarders ... MinGW's import libs are weak, which is why the original build defined them under their own names.`

**Nota sobre los exports "extra":** de los 6 exports que our `wxrsys.dll` tiene y el
upstream no, **3 son los `Wxr*`** (el nombre interno de la implementacion, visible porque
`__declspec(dllexport)` tambien lo exporta) y **3 son la API de strings de WinRT**
(siguiente seccion). Los nombres publicos originales (`CreateFileW`, etc.) exporta el
`.def` y por eso `dumpbin` no los cuenta como "nuevos" respecto al upstream.
### 4.2 `WindowsCreateString`, `WindowsGetStringLen`, `WindowsGetStringRawBuffer`

Estaban **ausentes** en el `wxrsys.dll` original. Sin ellos, cualquier aplicacion que use
`HSTRING` falla. El comentario en `src\layer\wxrcompat.inc` (L31) lo documenta:

> `/* WindowsCreateString / WindowsGetStringRawBuffer / WindowsGetStringLen were MISSING from wxrsys.dll. */`

`WindowsDeleteString` **no** se exporta, igual que en el upstream: la gestion de ciclo de vida
la hace el `combase.dll` de Windows 10.

---

## 5. Fallos encontrados y corregidos durante el port

### 5.1 `E_ILLEGAL_DELEGATE_ASSIGNMENT` definido a mano

`src\dcomp\src\comp_light.c` L11-13:

```c
#ifndef E_ILLEGAL_DELEGATE_ASSIGNMENT
#define E_ILLEGAL_DELEGATE_ASSIGNMENT ((HRESULT)0x80000018L)
#endif
```

La SDK de MSVC no define esta constante (si existe en WinRT/Win10, no en el header de la
SDK 10.0.26100.0 usado aqui). Sin el `#define`, el compilador da `error C2065`.
El cast `(HRESULT)0x80000018L` es explicito a proposito: el valor es un `HRESULT` de
32 bits con bit de error, y sin el cast MSVC lo trunca a `int`.

### 5.2 Asignaciones encadenadas de punteros a funcion

`src\dcomp\src\dcomp_hstring.c` L146-153. El codigo original (MinGW) hacia:

```c
g_create = g_delete = g_len = g_raw = NULL;
```

MSVC compara los cuatro tipos de puntero a funcion entre si al encadenar y emite
C4113 / C4047 / C4057. GCC y MinGW aceptan la cadena en silencio, asi que el problema solo
aparece en la compilacion MSVC.

El codigo actual desdobla las cuatro asignaciones, con un comentario que explica el motivo
(L146-149) para que nadie lo "simplifique" de nuevo.

Ademas, en L138-144, el `GetProcAddress` (que devuelve `FARPROC`) se convierte a puntero a
funcion **pasando por `void*`**, que es la forma sancionada por el estandar de "lavar" el
tipo; un cast directo produce C4113/C4047.

### 5.3 Consistencia de tipos en `wxrwin8.inc` / `wxr_hstring.c` (C4113)

`void*` vs `LPVOID` vs punteros a funcion con `WINAPI` vs `__cdecl`. Unificado a las
declaraciones de la SDK.
### 5.4 El empaquetado no se ejecutaba desde el IDE  <- **el fallo que reporto el usuario**

**Sintoma:** tras borrar `out\` y compilar la solucion, se generaban todos los binarios pero
**no** aparecian `out\release\` ni `out\release.zip`.

**Diagnostico:** el empaquetado vivia en `src\package\package.vcxproj`, un proyecto con
`ConfigurationType=Utility`. Un proyecto `Utility` **no tiene salida de compilador**, y el
IDE de Visual Studio **no ejecuta de forma fiable su target `Build`**. Por tanto el hook
`BeforeTargets="Build"` que invocaba `package.proj` **nunca se disparaba** desde el IDE,
aunque MSBuild por linea de comandos si lo hiciera (de ahi que las pruebas CLI pasaran y
el IDE fallara).

**Correccion:** mover el hook a `src\wxrpkg\wxrpkg.vcxproj`, un proyecto `Application` real
que el IDE siempre compila:

```xml
<Target Name="BuildReleasePackage" AfterTargets="Build">
  <MSBuild Projects="..\package\package.proj"
           Properties="RepoRoot=$(WxrRepoRoot);Configuration=$(Configuration);Platform=$(Platform);
                       InstallerBin=...;MakeArchive=true" />
</Target>
```

`wxrpkg` ademas lleva un `ProjectReference` a los otros 13 productores, lo que garantiza el
**orden de construccion** (MSBuild no garantiza el orden de los proyectos de una solucion).

### 5.5 `$(SolutionDir)` vacio fuera de una compilacion de solucion

Los 13 proyectos C++ usaban `$(SolutionDir)out\` y `$(SolutionDir)obj\`. `$(SolutionDir)`
solo se define cuando MSBuild conduce una compilacion de *solucion*; al compilar un proyecto
individual desde el IDE ("Rebuild Project") queda vacio, de modo que
`$(SolutionDir)out\dcomp\` colapsaba a `out\dcomp\` **relativo a la carpeta del proyecto** y
los binarios se dispersaban por `src\<name>\out\...`.

**Correccion:** `Directory.Build.props` en la raiz del repo:

```xml
<PropertyGroup>
  <WxrRepoRoot>$(MSBuildThisFileDirectory)</WxrRepoRoot>
</PropertyGroup>
```

y todos los proyectos usan `$(WxrRepoRoot)out\` / `$(WxrRepoRoot)obj\`.

> `Directory.Build.props` lo importa automaticamente `Microsoft.Common.props` **antes** de
> `Microsoft.Cpp.Default.props`. No anadir un `<Import>` explicito: produce
> `warning MSB4011` (importacion doble).

### 5.6 `WxrInstaller.exe` se empaquetaba dos veces (59 ficheros en vez de 57)

MSBuild copia la salida de un proyecto referenciado en el `$(OutDir)` del proyecto que lo
referencia (item `_ReferenceOutputsToCopyLocally`). Como el `OutDir` de `wxrpkg` es
`out\layer\` -- el directorio *Layer* que se distribuye -- el `.NET` acababa dentro de
`layer\` **y** en la raiz del release.

**Correccion:** `<Private>false</Private>` en los `ProjectReference` del instalador.

### 5.7 `WxrInstaller.csproj` solo define `AnyCPU`

Un `ProjectReference` desde un proyecto x64 fallaba con *"BaseOutputPath/OutputPath is not
set ... Configuration='Release' Platform='x64'"*.

**Correccion:** `SetConfiguration` / `SetPlatform` explicitos en cada `ProjectReference`:

```xml
<ProjectReference Include="..\installer\WxrInstaller\WxrInstaller.csproj">
  <SetConfiguration>Configuration=Release;Platform=AnyCPU</SetConfiguration>
  <SetPlatform>Platform=AnyCPU</SetPlatform>
  <Private>false</Private>
</ProjectReference>
```

### 5.8 `package.proj` fijaba `bin\Release\` de forma absoluta

La salida del instalador depende de la configuracion (`bin\Debug\` vs `bin\Release\`).
`InstallerBin` es ahora sobreescribible, y `wxrpkg.vcxproj` lo calcula.

---

### 5.9 `malloc`/`free` sin prototipo en `wxrlaunch.inc` (bug real en x64)

`src\launcher\wxrlaunch.inc` usa `malloc` y `free` pero **no incluye `<stdlib.h>`**. El
camino del lanzador (`src\launcher\wxrrun.c`) lo incluye en su L16, pero el camino del
*broker* (`src\broker\wxrsvc.c` -> `wxrbroker.inc` -> `wxrlaunch.inc`) **no**: su cadena de
includes es `<windows.h>`, `<stdio.h>`, `<string.h>`, `<tlhelp32.h>`, `<dbghelp.h>`,
`<stdarg.h>` y nada mas.

Sin prototipo, MSVC asume que `malloc` devuelve `int` (aviso **C4013**) y avisa
despues de la truncacion a puntero (aviso **C4312**). En x64 eso no es cosmetico: el
valor de retorno de 64 bits se trunca a 32 y el puntero resultante es basura, con lo que
`free(old)` despondaria memoria arbitraria.

Corregido incluyendo `<stdlib.h>` y `<stdio.h>` en `wxrlaunch.inc` (L10-15), de modo que el
fichero es autocontenido y no depende de lo que incluya el que lo usa.

De paso, la composicion de `PATH` (L86-87) reservaba `n + 2*MAX_PATH + 8` bytes cuando el
contenido puede llegar a `2*MAX_PATH + 26` cuando `PATH` esta vacio: **desbordamiento de
heap**. Ahora reserva `(size_t)n + 2*MAX_PATH + 32` y usa `_snprintf` con el limite
explicito.

### 5.10 La macro `RC` estaba definida dos veces con significados distintos

`src\dcomp\src\dcomp_visual.c` definia:

```c
#define RC(T) ((HRClip *)((CView *)(T))->obj)      /* L78  -- RectangleClip publico */
...
#define RC(t) ((InsetClip *)((PartnerT *)(t))->o)   /* L378 -- Private::IRectangleClip */
```

La segunda definicion **sombreba** a la primera a partir de L378. En el estado actual los
dos usos estan en regiones disjuntas (L80-83 y L379-383), asi que no habia comportamiento
erroneo, pero cualquier uso nuevo de `RC` a partir de L378 habria recibido el cast
equivocado **en silencio**, que es la peor forma de fallo posible.

Renombrada la segunda a `IRC` (*InsetClip RectangleClip*), con un comentario que explica la
distincion. La primera mantiene su nombre porque es la que se usa en mas sitios.

---

## 6. La compilacion en la CLI (herramienta de diagnostico, no se versiona)

```cmd
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
cd /d C:\Users\JoseusZPC\source\repos\WxrFork0
MSBuild.exe WxrFork0.slnx /t:Rebuild /p:Configuration=Retail /p:Platform=x64 /v:m /nologo /nr:false /m:1
```

Notas importantes:

- `call` a `VsDevCmd.bat` y el `cl` **deben** ir en la **misma** invocacion de `cmd.exe`.
  `cl` se ejecuta en su propio proceso y no hereda el `PATH`/`INCLUDE`/`LIB` del `.bat`.
- `/nr:false` y `/m:1` evitan el cuelgue MSBuild/`cl.exe` observado con nodos paralelos.
- MSBuild 18.12 **no** acepta un `.slnx` y un `.vcxproj` en la misma linea de comandos
  (`MSB1008`).
- `cd /d` debe estar en la **misma** invocacion; una llamada separada a PowerShell pierde el
  directorio actual.

---

## 7. La puerta de la ISO -- Fase 1 completada

### 7.0 Lo que estaba roto (y por que el usuario seguia viendo el error)

El gate comparaba el build **como cadena literal**:

```c
/* ANTES -- src\wxrsetup\src\wxrsetup.c L568-569 */
best = known ? 2 : (!wcscmp(b, L"19041") && !wcscmp(arch_name(ar), L"x64") ? 1 : 0);
```

Consecuencia: **solo** el build exactamente `19041` pasaba a nivel 1 (aviso). Cualquier
otro build caia en nivel 0 -> **error duro**:

```
build 26300.9457 is not a 64-bit Windows 10 version 2004-22H2 image (build 19041.x)
```

La ISO del usuario es **Windows 11 25H2, build 26300.9457**. El mensaje no era un
"no soportado" real: era **un bug de comparacion de cadenas**. El error nunca iba a
desaparecer solo, ni con `--any-build` en la GUI (la GUI solo anade `--any-build`
cuando `anybuild=1`, que solo se escribia en el nivel 1 -> **circulo vicioso**: el
build novalido nunca llegaba a marcar `anybuild`).

Ademas el texto era doblemente incorrecto: 22000/22621/22631 son build **19045**, no
19041; y 26300 es Windows 11 25H2, no "Windows 10 2004-22H2".

### 7.1 Lo que hay ahora: un modelo de rangos por build

`src\wxrsetup\src\wxrsetup.c` L423-464 define un sistema de **niveles de build**
(*tiers*), compartido por las tres puertas que existian:

```c
#define WXR_BUILD_MIN     19041   /* el build 10.0.19041 (Win10 2004) es el minimo */
#define WXR_BUILD_TESTED  19041   /* build actualmente probado en la lista isos.txt */

static unsigned build_num(const WCHAR *s);   /* parseo numerico: "26300.9457" -> 26300 */
static int      build_tier(const WCHAR *b, const WCHAR *arch);
static const WCHAR *build_label(unsigned n); /* nombre legible de la version de Windows */
```

`build_tier()` devuelve:

| Nivel | Significado | Comportamiento |
|---|---|---|
| `2` | El build **figura en `isos.txt`** (probado) | Soportado, sin avisos. |
| `1` | Build numerico **>= 19041** y arquitectura `x64` (soportado pero no probado) | **Aviso**, y se escribe `anybuild=1` -> la GUI pasa `--any-build` sola. |
| `0` | Build < 19041, arquitectura != x64, o build ilegible | **Error duro**. |

Las tres puertas usan ahora el **mismo** criterio:

> **Nota de implementacion (importante).** La puerta de *inspeccion* (L612-613) es la que
> decide lo que ve el usuario: en una primera pasada de esta fase se creo `build_tier()` y
> se aplico a la puerta de *extraccion* (L955), pero la de *inspeccion* se quedo con la
> comparacion de cadena `!wcscmp(b, L"19041")` -- y **esa** es la que produce el error que ve
> el usuario. Se detecto al reauditar el codigo tras el primer build "verde" y se corrigio.
> La lesson: un build correcto no demuestra que el gate este bien; hace falta **ejercitar el
> binario real**, no solo la logica aislada.

| Puerta | Sitio | Antes | Ahora |
|---|---|---|---|
| Seleccion (`inspect`) | `wxrsetup.c` L611-621 | `wcscmp(b, L"19041")` | `build_tier(b, arch_name(ar))` |
| Extraccion | `wxrsetup.c` L947-960 | error salvo `--any-build` | aviso si es nivel >= 1; error solo si es nivel 0 |
| Empaquetado (`wxrpkg`) | `wxrpkg.c` L280-297 | `bn == 19041 ? 19045 : bn` | tabla de build -> version de producto |

Con esto, la ISO **26300.9457** del usuario pasa a **nivel 1**: la GUI muestra el estado
`OK` con un **WARN** y continua con la extraccion. El mensaje de error queda reescrito
para decir la realidad:

> not a 64-bit Windows 10 2004 (build 19041) or newer image

### 7.2 `data\isos.txt`: la lista de builds probados

Ahora tiene 14 lineas y documenta la politica de dos niveles: lo que aparece en la
lista es **probado**; lo que no aparece pero cumple `build >= 19041 && x64` se acepta
con un aviso. La lista sigue teniendo una sola entrada real:

```
19041.3803  x64  Windows 10 22H2 (19045.3803), Media Creation Tool ISO, December 2023
```

### 7.3 `wxrpkg.c`: build -> version de producto (`g_osver`)

El `if` unico se sustituyo por una tabla. Sin ella, una ISO 26300 reportaba la version
de SO **10.0.19045.0** (falsa), lo que hacia que el gate `os_min` de `wxrpkg add`
aceptase/rechazase incorrectamente los paquetes UWP:

| Build | Version de producto | Windows |
|---|---|---|
| 19041, 19042, 19043, 19044 | 19045 | Win10 20H1/21H1/21H2 (la imagen "2004" se actualiza a 22H2) |
| 19045 | 19045 | Win10 22H2 |
| 22000 | 22000 | Win11 21H2 |
| 22621 | 22621 | Win11 22H2 |
| 22631 | 22631 | Win11 23H2 |
| 26100 | 26100 | Win11 24H2 |
| 26300 | 26300 | Win11 25H2 (la ISO del usuario) |

### 7.4 `wxrclasses.inc`: los *feature detects* en lugar de tablas de bytes

El punto 5 del apartado 7.2 era el **fallo silencioso mas grave**: la capa identificaba el
build de la imagen comparando **bytes de codigo en RVAs fijos**:

```c
/* ANTES -- src\layer\wxrclasses.inc L167-183 */
static const BYTE tbEnforceForProcess[] = { 0x16F3FB, 0x726C94, ... };  /* por build */
```

Con una ISO 26300, **ninguna** entrada coincidia, y la capa hacia:

```
slog(... "build not known: shell-item apartment check left on, CShellItem not patched")
```

es decir: el parche del `CShellItem` **no se aplicaba**, y el *check* de apartamento
quedaba forzado. Eso es exactamente lo que produce `RPC_E_WRONG_THREAD` y "Cannot open
app package" al acceder a `StorageFile.Path` desde un hilo de trabajo.

Ahora los tres detectores son **estructurales**, no por build:

1. **El flag `s_tbEnforceForProcess`** (dato, no codigo): se busca en la **seccion
   ejecutable** un `mov reg, [rip+disp32]` (`8B 0D` / `8B 15`) cuyo desplazamiento
   apunte a datos **fuera** de la seccion ejecutable. Ese es el acceso al flag, y el
   desplazamiento da su direccion en **cualquier** build.
2. **La vtable `IShellItem2` del `CShellItem`**: se recorre `.rdata` buscando una tabla
   de punteros cuyos **6 primeros slots** resuelven (via `GetModuleHandleExW`) a
   `windows.storage` mismo. El *patch* (`w10item_patch`, `wxrstorage.inc` L198-205)
   **revalida** que `vt[3]` (`BindToHandler`) pertenece a ese modulo antes de escribir,
   de modo que un candidato equivocado es un **no-op**, no una corrupcion de memoria.
3. **El parche de "uso por hilo"**: se localiza por el patron `41 3B DE 74`
   (`cmp ebx, r14d; je`) en lugar de fijarlo al RVA `0x114962`.

Resultado: los parches se aplican **tambien** en 26300 (y en cualquier build futuro),
en lugar de omitirse en silencio.

### 7.5 Bug adicional corregido: `split_hive()` desinicializado

`src\wxrsetup\src\wxrsetup.c` L206 (`split_hive`) dejaba `*sub` **sin inicializar** en la
ruta de fallo, y hay **4** llamadas que **ignoran** el valor de retorno (L674, L685,
L696, L862) -> uso de puntero no inicializado (MSVC lo marca como C4703, tratado como
error). Corregido inicializando siempre `*hive` y `*sub`.

---
## 7-bis. Los warnings de la compilacion MSVC

Una compilacion limpia (`Rebuild`, configuracion `Retail`) produce **0 errores** y **74
avisos**, todos preexistentes del port MinGW -> MSVC (ninguno introducido por el
empaquetado). Antes de la Fase 1 eran **82**; los 8 eliminados eran bugs reales (ver
5.9 y 5.10). Reparto actual:

| Codigo | Cantidad | Significado | Gravedad |
|---|---|---|---|
| C4273 | 62 | "vinculacion de DLL incoherente" | **Benigno** |
| C4028 | 8 | parametro formal 2 distinto de la declaracion | Benigno |
| C4090 | 1 | puntero no constante (`memcpy` de un array `const`) | Benigno |
| C4026 | 1 | funcion con lista de parametros (`PKGSTUB` -> `(void)`) | Benigno |
| C4018 | 1 | signed/unsigned en comparacion | Benigno |
| C4244 | 1 | int -> float | Benigno |

### Por que C4273 (62) es inocuo

C4273 salta cuando la **declaracion local** de una funcion no coincide con la del header
de la SDK. En la capa esto es **intencional**: son stubs `__declspec(dllexport)` que
reexportan funciones de Win10 que Win7 no tiene, y su firma local se ajusta a lo que el
capa necesita.

Ejemplo (`src\layer\wxrntdll.inc` L127):

```c
__declspec(dllexport) void WINAPI QueryInterruptTimePrecise(PULONGLONG t) { ... }
```

El header de la SDK lo declara con otro tipo de retorno. Verificado con
`dumpbin /imports out\release\layer\wxrsys.dll`: **`QueryInterruptTimePrecise` NO aparece
en la tabla de importacion** - la capa lo resuelve en tiempo de ejecucion con
`GetProcAddress` (L129). Lo unico que hace el `__declspec(dllexport)` es **exportarlo**, y
ahi la firma local es la que manda.

Lo mismo ocurre con `OpenProcess` (`src\layer\wxrapisets.inc` L183-185), `CoCreateInstance`
(`wxrgdk.inc` L84), `AppPolicyGetMediaFoundationCodecLoading` (`wxrapisets.inc` L138) y el
resto: **todos se resuelven por `GetProcAddress`, ninguno se importa de forma estatica**.

> La unica excepcion a revisar seria un simbolo que *si* se importase de forma estatica y
> cuya firmaiese distinta de la del header. En la auditoria actual **no hay ninguno**.

### Los avisos que si eran bugs (corregidos)

**C4013 + C4312 (2 + 2) -- `malloc`/`free` sin prototipo.**
`src\launcher\wxrlaunch.inc` usa `malloc`/`free` pero **no incluye `<stdlib.h>`**. El camino
`wxrrun.c` si lo incluye, pero el camino del *broker* (`src\broker\wxrsvc.c` ->
`wxrbroker.inc` -> `wxrlaunch.inc`) **no**. Sin prototipo, MSVC asume que `malloc` devuelve
`int` (C4013) y luego avisa de la truncacion a puntero (C4312). En x64 eso no es cosmetico:
el valor de retorno de 64 bits se trunca a 32 y el puntero resultante es basura.
Corregido en 5.9.

**C4005 (1) -- macro `RC` redefinida.**
`src\dcomp\src\dcomp_visual.c` definia `RC` **dos veces con significados distintos**:
`RC(T) -> HRClip` (L78, el RectangleClip publico) y `RC(t) -> InsetClip` (L378, el
`Private::IRectangleClip` de WinUI). La segunda definicion **sombreaba** a la primera. En
el estado actual los dos usos estan en regiones disjuntas (L80-83 y L379-383), asi que no
habia comportamiento erroneo, pero cualquier uso nuevo de `RC` a partir de L378 habria
recibido el cast equivocado **en silencio**. Corregido en 5.10.

**C4101 (3) -- variables locales sin referencia.**
`cmd`, `dir` y `si` en `src\launcher\wxrrun.c`, `listf` en `src\launcher\wxr.c`. Codigo
muerto, eliminado.

### Los avisos que se dejan como estan (a proposito)

| Codigo | Sitio | Por que se queda |
|---|---|---|
| C4090 | `src\layer\wxrshell.inc` L571 | `memcpy(wa_disp_vt, d, sizeof d)` con `d` declarado `const void *const [24]`. El `const` del array se pierde al decaer a puntero; el contenido no se modifica. |
| C4026 | `src\layer\wxrapisets.inc` L156 | `PKGSTUB(name)` genera `LONG WINAPI name(void)`. En C `(void)` es una lista de parametros formal vacia valida; MSVC lo marca con `/W4`. Upstream usa la misma forma. |
| C4018 | `src\launcher\wxrpri.inc` L157 | `sec` es `int` (viene de `u16()`, 0..65535) comparado con `(unsigned)f->nsec`. El valor nunca es negativo. |
| C4244 | `src\dcomp\src\comp_eval.c` L411 | El resultado booleano de `x <= y` (int 0/1) se guarda en un `float`. Intencional. |

---

## 8-bis. La hoja de ruta

El plan de desarrollo del fork vive en **[HOJA-DE-RUTA.md](HOJA-DE-RUTA.md)** (11 fases, en
castellano). Se organiza alrededor de un unico objetivo:

> **Que cualquier aplicacion UWP / WinUI 3 / GDK de Windows 10 o Windows 11 se ejecute en
> Windows 7 SP1 x64 de forma nativa.**

Puntos que conectan con este documento:

| Fase de la hoja | Hallazgo relacionado |
|---|---|
| 1 (CI + tests) | La aritmetica de RVAs de 32 bits (wxr_near_stub) es la parte mas fragil (§3) |
| 1.5 (warnings) | §7-bis -- los 62 C4273 son inocuos; el CI debe fijarlos como baseline |
| 2 (ISO multi-version) | §7 -- la puerta por niveles de build ya esta implementada |
| 3 (fixups) | wxr_fix_titlebar y wxr_fix_winui_input parchean **sin validar el prologo**: con una ISO de Win11 pueden escribir en un offset arbitrario. **Es el primer item de la fase.** |
| 4 (binding) | g_wxr_forced[] = 149 entradas; g_wxr_apisib[] = 4. El contador de thunks (Fase 4.4) es lo que convierte esa tabla en algo mantenible |
| 8 (UI nueva) | La UI actual (src\installer\WxrInstaller\) **no se toca**. La UI nueva conduce el CLI; wxrpkg list --json ya es la API que consume |

---
## 8. Reglas del fork (no romper)

1. **No incluir binarios de Windows 10** en el repositorio ni en el release.
2. **No reasignar ordinales** en `wxrsys.def` a mano. Si hace falta, actualizar tambien la
   tabla de `ordmap\`.
3. **`dcomp.dll` debe conservar su tabla de exports byte-identica** a la del original.
4. **No mover el empaquetado a un proyecto `Utility`** -- el IDE no los compila.
5. **No usar `$(SolutionDir)`** en rutas de salida; usar `$(WxrRepoRoot)`.
6. **No anadir `<Import>` explicito** de `Directory.Build.props` en los `.vcxproj`.
7. Los 6 exports anadidos de `wxrsys.dll` (seccion 4) son intencionales.