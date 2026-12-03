# HOJA DE RUTA — WXR Fork

> **Objetivo norte:** que **cualquier** aplicación UWP / WinUI 3 / GDK de Windows 10 o Windows 11
> se ejecute en Windows 7 SP1 x64 **de forma nativa**, usando los binarios reales de Microsoft
> extraídos de la ISO del propio usuario.
>
> Esta hoja **reemplaza** a la hoja de ruta anterior de 10 fases (MinGW / `build.ps1`).

> ### Regla dura: el build es MSBuild, no scripts
>
> **El proyecto se compila exclusivamente con la toolchain de Visual Studio Community
> 2026 (MSBuild / MSVC v145).** Queda prohibido añadir un camino de build basado en
> scripts (`build.ps1`, `make.ps1`, `.sh`, `Makefile`, `CMake`, `ninja`) que pueda
> producir los binarios o el paquete. Esto no es negociable y aplica a todas las fases.
>
> Las menciones a `scripts\build.ps1`, `scripts\test-env.ps1`,
> `scripts\snapshot-env.ps1`, `scripts\diff-env.ps1`, `tests\run.ps1` y
> `scripts\fetch-deps.ps1` que aparecen más abajo **son envoltorios de conveniencia
> opcionales**, no el build. Concretamente:
>
> - El build canónico es `MSBuild WxrFork0.swordx /t:Build /p:Configuration=Release`
>   (o Build Solution / Ctrl+Shift+B en el IDE). `src\package\package.proj` es
> - El build canónico es `MSBuild WxrFork0.slnx /t:Build /p:Configuration=Release`
>   `out\release\` y `out\release.zip` sin ningún script.
> - `scripts\build.ps1` (Fase 0.2) es un *atajo* que invoca ese mismo MSBuild. Si
>   existe, no añade un camino de build: delega en MSBuild. Si no existe, la fase
>   sigue siendo válida: se compila desde el IDE o desde la CLI de MSBuild.
> - `scripts\fetch-deps.ps1` (Fase 9.4) descarga dependencias; no compila nada.
> - `tests\run.ps1` (Fase 1.2) lanza los ejecutables de test ya compilados por
>   MSBuild; no compila nada.
> - Los scripts que SÍ pueden vivir en el repo son los que ya trae upstream
>   (`tools\*.py`, `tools\*.ps1`) y los generadores de tablas
>   (`src\dcomp\tools\gen_*.py`), que no participan en el build de C.
>
> **Corolario para la CI (Fase 1.1):** el job de build debe invocar `msbuild` / el
> runner de VS, no `pwsh ./scripts/build.ps1`. Si el atajo existe, puede invocarse
> como *verificación adicional*, nunca como camino único de build.
> El proyecto ya no es ese: hoy es un port nativo **MSVC / Visual Studio 2026 / `.slnx`**,
> con el empaquetado re-arquitecturado y la puerta de ISO ya corregida.
>
> **Documento vivo.** Se actualiza al cerrar cada fase.
> **Idioma:** castellano. **Autor:** mantenedor del fork.

---

## 0. Estado real del proyecto a fecha de esta hoja

Todo lo de esta sección está **medido** sobre el árbol actual, no supuesto.

### 0.1 Toolchain y estructura

| Elemento | Estado actual |
|---|---|
| Toolchain | VS Community 2026 (18.12.12412.261), MSVC 14.52.37025, SDK 10.0.26100.0, toolset `v145`, targets `v180` |
| Solución | `WxrFork0.slnx` — 14 proyectos, configuraciones `Debug` / `Release` / `Retail` × `x64` |
| Gestión | MSBuild 18.12.3. `build.ps1` (MinGW) **ya no es el camino de build** |
| Empaquetado | `src\package\package.proj` — .proj autónomo invocado por `wxrpkg.vcxproj` (`BuildReleasePackage`). Sustituye a `scripts\make-release.ps1` |
| Release | `out\release\` = 57 ficheros, 0 `.pdb`; `out\release.zip` = 57 entradas |
| Componentes | `src\layer` (32 `.inc`, 711 KB) · `src\launcher` (5) · `src\broker` (2) · `src\rtstub` (17) · `src\dcomp` (6) |

### 0.2 Componentes y binarios que se producen

| Binario | Proyecto | Origen | Función |
|---|---|---|---|
| `wxrsys.dll` | `wxrsys` | `src\layer\*.inc` (32) | **La capa.** Intercepción, spoof de subsistema, reimplementación de DirectComposition, stubs WinRT |
| `dcomp.dll` | `dcomp` | `src\dcomp\gen\` (1,15 MB generados) | Sustituto de DirectComposition. 21 exports / 43 totales |
| `wxrstub.dll` | `wxrstub` | `src\rtstub\src\` (14 `.c` + `gen\rt_gen.c`) | Runtime de WinRT / activación / MSA / pickers. 2 exports |
| `wxrsvc.exe` | `wxrsvc` | `src\broker\wxrsvc.c` | **El broker.** Endpoint named-pipe, trae el registrador CoreMessaging |
| `wxr.exe` | `wxr` | `src\launcher\wxr.c` | **El launcher.** `wxr activate <AUMID>`, `wxr sync`, crea accesos directos del Menú Inicio |
| `wxrrun.exe` | `wxrrun` | `src\launcher\wxrrun.c` | Lanza una app con los redireccionamientos de la capa |
| `wxrsetup.exe` | `wxrsetup` | `src\wxrsetup\src\wxrsetup.c` | Motor de instalación: extrae la ISO, instala la capa |
| `wxrpkg.exe` | `wxrpkg` | `src\wxrpkg\src\wxrpkg.c` | Gestor de paquetes UWP: `add` / `remove` / `list` / `store` / `gdk` |
| `wxruninstall.exe` | `wxruninstall` | `src\launcher\wxruninstall.c` | Instala la capa en el sistema (registro, `Layer\override`) |
| `WxrInstaller.exe` | `WxrInstaller` (.NET 3.5) | `src\installer\WxrInstaller\Main.cs` | **El asistente gráfico de instalación.** NO se toca |
| `symname.exe` / `symq.exe` | `symname` / `symq` | `src\tools\` | Utilidades de PDB/símbolos |
| `exprcheck.exe` | `exprcheck` | `src\tools\exprcheck.c` | Verificador de expresiones (hoy manual) |

### 0.3 Superficie funcional ya existente (interfaz de línea de comandos)

Este inventario es **la base** sobre la que se construirá la UI gráfica nueva (Fase 9). Todo esto
ya funciona y no se re-implementa: la UI lo **conduce**.

```
wxrsetup  inspect | extract | install-layer | install-setup | register | status | components | purge | create
		  [--iso] [--root] [--any-build] [--bundle] [--edition] [--components] [--lines] [--expect] [--yes] [--keep-temp]

wxrsetup  inspect  ->  SALIDA CLAVE PARA LA UI (ya consumida por Main.cs L314-324):
		  rc=0 + "OK"    -> build probado
		  rc=0 + "WARN"  -> build soportado pero no probado  (dato: anybuild=1)
		  rc=1 + "FAIL"  -> build desconocido

wxrpkg    add | remove | list | store | gdk
		  [--root] [--all-users] [--any-os] [--check] [--download-only] [--force-update]
		  [--json] [--name] [--publisher] [--type] [--dependency] [--preserve-data] [--progress] [--help]

wxr       activate <PackageFamilyName!AppId> [args]   |   sync [/v]
wxrrun    [--root] ...
```

**`wxrpkg list --json` ya es una API JSON completa** — 14 campos por paquete
(`Name`, `Publisher`, `Architecture`, `ResourceId`, `Version`, `PackageFullName`, `InstallLocation`,
`IsFramework`, `PackageFamilyName`, `PublisherId`, `IsResourcePackage`, `Bundle`, `SignatureKind`,
`Staged`) más `Dependencies[]`, `Users` y `Status`. **Es el contrato que consumirá la UI nueva.**

### 0.4 Puntos de fricción medidos (la carne de las fases siguientes)

| # | Fricción | Ubicación | Impacto |
|---|---|---|---|
| F1 | `g_wxr_forced[]` = **149 entradas** resueltas con `strcmp` lineal, consultado 2–3 veces por import | `src\layer\wxrldr.inc` | Cuello de botella en arranque + mantenimiento manual |
| F2 | `g_wxr_apisib[]` = **4 entradas** manuales | `src\layer\wxrldr.inc:55` | Los api-sets de Win11 no se resuelven |
| F3 | `g_wxr_never[]` = 15 entradas | `src\layer\wxrldr.inc:62` | Blindaje, OK |
| F4 | `data\ordmap\` = 31 ficheros de texto, parseados en caliente por import | `src\layer\` | I/O por línea |
| F5 | `src\wxrsetup\data\files.txt` = **143 entradas** de una sola ISO | `src\wxrsetup\data\files.txt` | No cubre Win11 |
| F6 | **3 fixups con RVA hardcodeado**, 2 **sin validación de prólogo** | `wxr_fix_titlebar` (`0x18F00`), `wxr_fix_winui_input` (`0x216D0`) | **Escritura arbitraria en memoria con ISO de Win11** |
| F7 | `slog()` hace `fopen`/`fclose` por línea | `src\layer\wxrsys.c` | Miles de I/O en el arranque |
| F8 | `g_wxr_classic[]` (21) manual | `src\layer\wxractivation.inc` | DLLs clásicas de Win7 mapadas a mano |
| F9 | **No existe** `tests\`, `.github\`, `scripts\`, `docs\`, `VERSION`, `CHANGELOG.md`, `CONTRIBUTING.md` | raíz | Sin red de seguridad ni documentación |
| F10 | `.suo` de VS guarda nombres de proyecto obsoletos → `MSB4025` | `.vs\WxrFork0.slnx\v18\.suo` | Rompe builds; ya hay `fix-vs-stale-package.cmd` |
| F11 | 74 warnings MSVC (C4273 ×62, C4028 ×8, resto cosmético) | todo el árbol | Ruido que oculta bugs |
| F12 | 32 `.inc` de 711 KB, todo recompila al tocar una línea | `src\layer\` | Iteración lenta, nada testeable aislado |
| F13 | Sin `VERSION` único; `layer.txt` dice "WXR layer 0.2" hardcodeado | `src\layer\` | Versionado disperso |

### 0.5 Lo que YA está hecho (no rehacer)

- ✅ **Port a MSVC / VS 2026 / `.slnx`** — 14 proyectos, `Debug`/`Release`/`Retail` × x64, build limpio.
- ✅ **Empaquetado re-arquitecturado** — `package.proj` reproduce el árbol del zip oficial, sin `.pdb`.
- ✅ **Puerta de ISO por niveles de build** (`build_tier`) — el bug `build 26300.9457 is not a 64-bit Windows 10 version 2004-22H2 image` está **corregido y verificado end-to-end con el binario real**.
- ✅ **Feature-detects estructurales** en `wxrclasses.inc` — los parches por build pasaron a detección por estructura de la imagen.
- ✅ **Tabla build → versión de producto** en `wxrpkg.c` (19041→19045; 22000/22621/22631/26100/26300→sí mismas).
- ✅ **Verificación de superficie de exports** — `dcomp.dll` 21/43 LOST=0, `wxrstub.dll` 2/2 LOST=0, `wxrsys.dll` 461/467 LOST=0.
- ✅ **Triaje de warnings** 82 → 74.
- ✅ **Mezcla de نسخ** — ninguna.

---

## 1. Principios (se respetan)

| Regla | Cómo se aplica |
|---|---|
| **No romper lo que funciona** | Cada fase es aditiva. Los refactors solo con test que cubra el comportamiento previo |
| **No restar, sumar** | Priorizo *feature* sobre *rewrite*. La limpieza viene después de que algo funciona |
| **VxKex se queda** | No se reimplementa VxKex. Se trabaja alrededor de él y se documenta |
| **Win10 = máquina principal** | Todo el toolchain de tests es Win10; Win7 se valida a mano en una VM |
| **Escalable** | Cada fase deja la siguiente más barata |
| **La UI del instalador no se toca** | `src\installer\WxrInstaller\` es intocable. La UI nueva es **otra** aplicación |
| **El CLI es el backend** | `wxrsetup`/`wxrpkg`/`wxr`/`wxrrun` siguen siendo la fuente de verdad. La UI los conduce, no los reemplaza |

### 1.1 Regla de oro del proyecto

> **Ningún cambio de comportamiento sin un test que lo cubra y sin un flag para volver atrás.**

Concretamente: cada feature nueva entra detrás de un flag (`WXR_*` en el entorno, o una clave en
`environment.ini`) y **el valor por defecto preserva el comportamiento actual**. Eso da *rollback
instantáneo* si algo falla en la máquina de un usuario.

---

## 2. La Estrella Norte: qué significa "ejecutar CUALQUIER app UWP"

Desglosar el objetivo en sub-objetivos verificables. Cada fase posterior mapea a uno o varios.

### 2.1 Los siete sub-objetivos

| # | Sub-objetivo | Métrica de éxito |
|---|---|---|
| **N1** | **Extraer** cualquier ISO de Win10 22H2 **o Win11** sin tocar el loader | `wxrsetup extract` termina 0 para 19041, 19045, 22621, 26100, 26300 |
| **N2** | **Instalar** cualquier paquete `.msix`/`.appx` en el entorno Win7 | `wxrpkg add <paquete>` termina 0 para una app de Win11 y una de Win10 |
| **N3** | **Arrancar** la app: splash, render, interacción, sin pantalla negra | Verificación visual de las 6+ apps de referencia |
| **N4** | **Bindings** completos: ninguna app falla por un import no resuelto | Contador de thunks de logging = 0 para apps de referencia |
| **N5** | **Fixups** correctos en cualquier build (no solo 19041) | Alpha mask, titlebar y WinUI input funcionan con ISO de Win11 |
| **N6** | **API sets** de Win11 resueltos automáticamente | Cobertura > 95% de los imports reales de la imagen |
| **N7** | **Experiencia gráfica**: instalar, quitar, ejecutar, accesos directos | La UI nueva cubre el 100% de las operaciones de `wxrpkg`/`wxr` |

### 2.2 Mapa sub-objetivo → fase

```
N1 ──► Fase 2   N2 ──► Fase 4   N3 ──► Fase 3, 5   N4 ──► Fase 4
N5 ──► Fase 3   N6 ──► Fase 4   N7 ──► Fase 9
```

**Dependencias duras:**
- **Fase 3 (fixups) y Fase 4 (bindings) son una sola cosa práctica.** Extraer la ISO de Win11 es
  fácil; lo difícil es que la app *funcione* con esos binarios. Por eso van juntas en la práctica,
  aunque se implementen en fases separadas.
- **Fase 1 (tests) bloquea todo lo demás.** Sin red de seguridad, las fases 3 y 4 son tiro al aire.

---

## 3. Fases

Estimaciones en **días de trabajo efectivo** de una persona.

| Fase | Contenido | Esfuerzo | Riesgo | ¿Rompe algo? |
|---|---|---|---|---|
| 0 | Cimientos: baseline, inventario, entorno de pruebas | 1 | Bajo | No |
| 1 | CI + red de tests + triaje de warnings | 4 | Bajo | No |
| 2 | ISO multi-versión (Win10 + Win11) | 5 | Bajo | No |
| 3 | Fixups multi-build (eliminar RVA hardcodeados) | 6 | **Medio** | No (degrada) |
| 4 | Escalabilidad del binding (api-sets, thunks, forgings) | 6 | Bajo | No |
| 5 | Estructura del layer: dividir `.inc`, encapsular estado | 5 | Medio | No (verificado) |
| 6 | Rendimiento (slog, hashes, cachés) | 3 | Bajo | No |
| 7 | Seguridad del broker y modos de ejecución | 3 | Medio | No |
| 8 | Interfaz gráfica nueva: **instalar, quitar, ejecutar, accesos directos** | 8 | Bajo | No |
| 9 | Release engineering + dependencias + licencias | 3 | Bajo | No |
| 10 | Documentación técnica | 3 | Bajo | No |

**Total: ≈ 47 días.**

### 3.1 Grafo de dependencias

```
Fase 0 ──► Fase 1 ──┬──► Fase 2 ──► Fase 3 ──┬──► Fase 5 ──► Fase 6
 (base)    (red de     (ISO)     (fixups)     │    (estructura) (perf)
			seguridad)                          │
											   ├──► Fase 4 ──────────┐
											   │    (binding)        │
											   │                     ▼
											   │              Fase 8 (UI nueva)
											   │                     │
											   └──► Fase 7 ──► Fase 9 (release)
													(seguridad)      │
																   ▼
															Fase 10 (docs)
```

### 3.2 Reglas de transicion entre fases

- Una fase no empieza hasta que la anterior cumple **su criterio de salida**.
- Cada fase arranca con su **commit de baseline** (`git tag wxr-fase-N-baseline`) — *lo hace el
  mantenedor del fork, no la IA*.
- Si una fase rompe algo, se revierte al tag. Cada fase debe ser reversible en minutos.

---

## FASE 0 — Cimientos y línea base 🟢 (1 día)

**Objetivo:** que cualquier cambio posterior sea medible y reversible.

### 0.1 Congelar la línea base
- [ ] `git tag wxr-0.3-baseline` sobre el commit actual *(tarea del mantenedor)*
- [ ] Rama de trabajo por fase: `feature/fase-N-...`; nunca commit directo a `main`
- [ ] `CHANGELOG.md` con el estado actual: *"funciona con 19041.3803, build limpio, 74 warnings"*
- [ ] `VERSION` (un único fichero) con la versión actual del fork → Fase 9 lo consumirá

### 0.2 Baseline de builds reproducible
- [ ] Fijar por escrito la toolchain exacta: VS 18.12.12412.261 / MSVC 14.52.37025 / SDK 10.0.26100.0 / toolset `v145`
- [ ] Script `scripts\build.ps1` (nuevo, **no** el `build.ps1` de MinGW) que invoque MSBuild con:
	  `/t:Build /p:Configuration=Release /p:Platform=x64 /v:m /nologo /nr:false /m:1`
- [ ] `scripts\build.ps1 -OutputDir out2` para no pisar `out\` (comparación en paralelo)
- [ ] `scripts\build.ps1 -Retail` → debe generar `out\release\` y `out\release.zip`
- [ ] Fijar el **baseline de warnings = 74** y hacer que el script falle si sube

### 0.3 Las apps de referencia (checklist de regresión manual)
- [ ] Documentar exactamente qué apps funcionan hoy y **cómo se sabe**:
  - Calculadora (`Microsoft.WindowsCalculator_8wekyb3d8bbwe!App`)
  - Media Player (`Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic`)
  - Reloj / Alarmas (`Microsoft.WindowsAlarms_8wekyb3d8bbwe!App`)
  - Microsoft Store (`Microsoft.WindowsStore_8wekyb3d8bbwe!App`)
  - WinUI 3 Gallery
  - Weather / MSN
- [ ] Para cada una: *arranca, splash, render, interacción* — checklist de 4 puntos, marcada ✅/❌
- [ ] **Añadir una app de Win11** como objetivo (la que hoy falla) → será la vara de medir de las Fases 2–4

### 0.4 Entorno de pruebas
- [ ] `scripts\test-env.ps1` verifica: raíz de WXR, ISO presente, apps registradas, `environment.ini` coherente
- [ ] `scripts\snapshot-env.ps1` guarda estado de `environment.ini` + registro de paquetes → diff entre fases
- [ ] `scripts\diff-env.ps1 <snapshot-a> <snapshot-b>` → salida unificada
- [ ] `scripts\clean-vs-cache.cmd` (equivalente portable de `fix-vs-stale-package.cmd`) para el gotcha F10

✅ **Criterio de salida:** tag hecho, `build.ps1` limpio y con baseline de warnings, checklist de 6+
apps escrito, snapshot reproducible.

---

## FASE 1 — CI + tests automáticos + triaje de warnings 🔴 (4 días)

**Objetivo:** red de seguridad. No toca la lógica → **cero riesgo de romper nada**. Es la fase con
más retorno de todo el plan.

### 1.1 CI de compilación (1,5 días)
- [ ] `.github\workflows\ci.yml` con `on: [push, pull_request]`
- [ ] Runner: `windows-2022` con `microsoft/setup-msbuild@v2` + `ilammy/msvc-dev-cmd@v1`
	  (toolset `v145`, arch x64) — **la vía correcta para MSVC**, no MSYS2/MinGW
- [ ] Job `build`: compilar `WxrFork0.slnx` en `Release` y en `Retail`; falla si hay error
- [ ] Job `package`: ejecutar `scripts\build.ps1 -Retail` y verificar que `out\release.zip` existe
	  y que **no contiene ningún `.pdb`**
- [ ] Job `warnings`: comparar el recuento de warnings contra el baseline (74) → **falla si sube**
- [ ] Caché de `out\` y `deps\`

### 1.2 Test del loader (1,5 días)
- [ ] `tests\` con ejecutables en C que devuelven exit code ≠ 0 (coherente con el estilo del proyecto)
- [ ] **`wxr_export`**: nombre, ordinal, *forwarder*, *forwarder circular* (debe terminar), profundidad > 8
- [ ] **`wxr_near_stub`**: el RVA de 32 bits debe caber → `assert(rva <= 0xFFFFFFFF)`.
	  **Este es el riesgo nº1 del proyecto** (aritmética de stubs near)
- [ ] **TLS** con `STATUS_IMAGE_NOT_AT_BASE`: `pend = base - imagebase`, `callbacks - pend`
- [ ] **`wxr_proc`**: la escalera completa de resolución
	  (forzado → export del módulo → `wxrsys` → DLL clásica de Win7 → thunk)
- [ ] **`find_slack`**: PE con slack, PE sin slack, PE con última sección escribible
- [ ] `tests\run.ps1` → integrable en CI, exit code agregado

### 1.3 Test del generador de tablas (0,5 día)
- [ ] **Determinismo**: correr `gen_dcomp_tables.py` dos veces → hash idéntico.
	  Si no, el build no es reproducible (rompe el diff de la Fase 9)
- [ ] `strip_stubs.py` elimina exactamente los métodos definidos a mano
- [ ] `tools\expr_tests.txt` → test con exit code (hoy `exprcheck` es manual)

### 1.4 Test de las tablas de fixups (base de la Fase 3) (0,5 día)
- [ ] Recorrer **todas** las tablas de fixups `{rva, bytes[], build}` y verificar que los bytes
	  declarados coinciden con el build de referencia → avisa al cambiar la ISO de referencia
- [ ] Detectar **cualquier fixup con RVA hardcodeado sin validación de prólogo** → falla el CI.
	  Esto convierte la F6 (riesgo de corrupción de memoria) en un invariante permanente

### 1.5 Triaje restante de warnings (0,5 día)
- [ ] Los 62 × **C4273** (`__declspec(dllexport)` con firma local distinta): benignos, los stubs **no**
	  se importan estáticamente, se resuelven por `GetProcAddress`. → **silenciar por función** con
	  un pragma puntual, no cambiar la firma
- [ ] Los 8 × **C4028**: misma clase → silenciar
- [ ] C4090 / C4026 / C4018 / C4244 (1 cada uno): cosméticos del estilo upstream → corregir
- [ ] Objetivo: **baseline 74 → 0-5**, sin cambiar comportamiento
- [ ] ⚠️ **No** usar `-Werror` de golpe: genera fricción. Contador contra baseline.

✅ **Criterio de salida:** CI en verde en GitHub, 20+ tests del loader, baseline de warnings fijado
y la regla "ningún fixup sin prólogo" automatizada.

---

## FASE 2 — La ISO multi-versión 🟢 (5 días)

**Objetivo:** que `wxrsetup` acepte y extraiga ISOs de **Win10 (todas las 22H2) y Win11**, sin tocar
el loader. Desbloquea la petición concreta.

### 2.1 Formato v2 de `isos.txt` (1 día)
Hoy: `19041.3803  x64  Windows 10 22H2 (19045.3803), Media Creation Tool ISO, December 2023`.
El parser (`wxrsetup.c:566`) solo lee `%63ls %31ls` → build.rev + arch. El resto se ignora.

- [ ] `read_iso_table()` nuevo que lee los 5 campos
- [ ] Mantener el parser viejo como **fallback** si el archivo tiene 3 campos → cero riesgo
- [ ] La comparación deja de ser *build.rev exacto* → pasa a **rango de build** (`>=22000` ⇒ Win11)

### 2.2 Eliminar los hardcodes de 19041 (1 día)

| Sitio | Antes | Después |
|---|---|---|
| `wxrsetup.c:612-613` | `!wcscmp(b, L"19041") && x64` | `build_tier(b, arch_name(ar))` *(ya hecho)* |
| `wxrsetup.c:617-621` | mensaje "build 19041.x" | mensaje genérico con el build real + rango soportado *(ya hecho)* |
| `wxrpkg.c:280-297` | `bn == 19041 ? 19045 : bn` | tabla build→versión de producto *(ya hecho)* |

- [ ] El `osversion` de la tabla es la versión que **ven las apps**. 19041 → `10.0.19045.0`
	  (el truco del enablement 22H2). 22621 → `10.0.22621.0`. 26100 → `10.0.26100.0`
- [ ] Esto reemplaza el hardcode por **dato** → cubre Win11 automáticamente

### 2.3 Política `--any-build` (0,5 día)
- [ ] Build de familia conocida (cualquier 22H2, cualquier Win11 x64) → extraer con aviso informativo
- [ ] Build de familia desconocida (25xxx, Win10 21H2 1607) → exigir `--any-build` explícito
- [ ] `inspect` devuelve veredicto de 3 niveles:
	  - `supported` — probado y verificado
	  - `plausible` — familia conocida, no verificado → *"pruébalo, y si falla repórtalo"*
	  - `unknown` — requiere `--any-build`
- [ ] **Exit codes distintos**: `0` = supported, `0` + WARN = plausible, `1` = unknown → automatizable
- [ ] ⚠️ La UI ya consume este contrato (`Main.cs` L314-324) → **no cambiarlo**

### 2.4 `wxrpkg --any-os` y `os_min` (0,5 día)
- [ ] Con `g_osver` correcto por tabla (2.2), las apps de Win11 que piden `10.0.22000+` se
	  instalarán solas en un entorno 22621
- [ ] Mantener `--any-os` como escape
- [ ] Documentar: **el entorno se presenta con la versión de la ISO instalada**

### 2.5 Manifiesto de ficheros multi-versión (1,5 días)
- [ ] `src\wxrsetup\data\files.txt` tiene **143 entradas** de 19041.3803. Win11 tiene DLLs nuevas
	  y algunas cambiadas
- [ ] Extraer el manifiesto de la ISO de Win11 → comparar → diff
- [ ] Convertir en multi-manifiesto: `data\files-win10.txt`, `data\files-win11.txt`, con selector por *kind*
- [ ] **Opcional y muy valuable**: `tools\gen_files.py` que genera el manifiesto desde una ISO
	  (como ya hace `genordmap.py` con *pefile*) → elimina el mantenimiento manual
- [ ] ⚠️ Las DLLs de Win11 pueden depender de APIs que Win7 no tiene. El manifest por versión debe
	  ser **explícito**: no basta con "copiar más cosas"

### 2.6 Documentar la compatibilidad por build (0,5 día)
- [ ] `docs\compat.md`: tabla build → estado (*probado* / *funciona con `--any-build`* / *no soportado*)
- [ ] `wxrsetup inspect` debe **imprimir** esa referencia (flag `--compat`, no por defecto:
	  el output se consume por la UI)

✅ **Criterio de salida:** `wxrsetup inspect` da veredicto correcto para 19041, 19045, 22621, 26100,
26300; `wxrsetup extract` (sin flags) extrae Win11; **las apps de Win10 siguen funcionando idénticas**.

---

## FASE 3 — Fixups multi-build: la generalización 🟠 (6 días)

**Objetivo:** que los parches por RVA funcionen en cualquier build soportado. Esta es la fase que
hace que el soporte multi-ISO sea **real**, no solo extracción.

### 3.1 Unificar las tablas de fixups (1,5 días)

Hoy hay tablas dispersas con formatos distintos:

| Sitio | Formato | Campos |
|---|---|---|
| `wxrclasses.inc:169` | `{DWORD code, flag, vt; BYTE bytes[6]; const char *build;}` | rva + flag + vtable |
| `wxrclasses.inc:183` | `{DWORD rva; BYTE bytes[6]; const char *build;}` | rva |
| `wxrldr.inc:511+` | RVA hardcodeado | rva (sin bytes) |
| `wxrldr.inc:558` | RVA hardcodeado | rva |
| `wxrldr.inc` (fix_winui_input) | RVA hardcodeado | rva |

Formato único propuesto en `src\layer\wxrfixups.inc`:

```c
typedef struct {
	DWORD        rva;         /* offset en la imagen */
	BYTE         pro[12];     /* prólogo esperado (0 = no validar) */
	DWORD        pro_len;     /* bytes a comparar */
	const char  *module;      /* "windows.storage", "twinapi.appcore", ... */
	const char  *builds;      /* "19041" | "22000-22621" | "*" */
	DWORD        patch_len;
	BYTE         patch[16];   /* el parche a aplicar */
	const char  *what;        /* descripción, va al log */
} WxrFixup;
```

- [ ] Migrar los 5 sitios a este formato
- [ ] El build se evalúa contra el build real de la **imagen instalada** (leído de `environment.ini`),
	  no contra una constante
- [ ] `builds = "*"` → aplica a todos (para los fixups independientes del build)
- [ ] **Logging unificado**: un solo mensaje por fixup aplicado/omitido → diagnóstico instantáneo
- [ ] ⚠️ `builds = "*"` **prohibido** si `pro_len == 0` (ver 3.2). El CI lo bloquea.

### 3.2 Cerrar el agujero de seguridad (1 día) ⚠️ **PRIORITARIO**

Los RVA hardcodeados **sin validación de prólogo** son el problema mayor:

| Fixup | RVA | ¿Valida prólogo? |
|---|---|---|
| `wxr_fix_alphamask` | `0x133D70` | ✅ sí (12 bytes) |
| `wxr_fix_titlebar` | `0x18F00` | ❌ **NO** |
| `wxr_fix_winui_input` | `0x216D0` | ❌ **NO** |
| XAML `EndDraw` | `0x62B936` | ✅ sí |

- [ ] Convertir los **2 sin validación** a validar prólogo (como ya hace `storage_noaffinity`)
- [ ] Si el build no coincide → **no parcheas** (degrada en vez de corromper memoria)
- [ ] Esto es una **mejora de seguridad real**: hoy, con una ISO de Win11, el titlebar parcheado a
	  ciegas puede escribir en un offset arbitrario
- [ ] **Este ítem es el primero de la fase**: es un parche sobre parches, no un rewrite

### 3.3 Extraer los RVA de los PDBs públicos (1,5 días)
- [ ] Ya existe `tools\getpdb.py` (descarga PDBs de Microsoft por GUID) → reutilizar
- [ ] `tools\symname.exe` (en `out\tools\`) extrae el nombre del símbolo desde un RVA
- [ ] Crear `tools\gen_fixups.py`:
	  1. Para cada símbolo de interés (`AlphaMask::Impl::UpdateIfAvailable`,
		 `CoreApplicationViewTitleBar::get_Height`, `IsPointerInputOnUIThread`)
	  2. Descargar el PDB del build
	  3. Obtener el RVA **por nombre de símbolo** (robusto, no por dirección)
	  4. Leer los primeros N bytes del binario → generar la fila de la tabla
- [ ] Resultado: los fixups dejan de estar escritos a mano → **añadir un build = regenerar la tabla**

### 3.4 El "probe" en runtime: buscar por patrón, no por dirección (1,5 días)
Para los fixups donde el RVA cambia entre builds, la técnica profesional es buscar el código por
**patrón**, no por dirección:

- [ ] Implementar `wxr_find_by_pattern(BYTE *mod, const BYTE *pat, int pat_len, int max_hits)`
	  → busca la secuencia en la sección de código
- [ ] Buscar el prólogo único de la función (ej. el `mov ecx, [rip+rel]` de `storage_noaffinity`)
	  → obtener el RVA dinámicamente
- [ ] Esto hace el fixup **independiente del build para siempre**
- [ ] Prioridad: `storage_noaffinity` (ya tiene tabla de 2 builds → convertir a búsqueda por patrón)
- [ ] Aplicar el mismo patrón a los 3 fixups del loader

### 3.5 Compatibilidad de las DLLs de Win11 (0,5 día)
- [ ] Las DLLs de Win11 pueden llamar APIs de Win8+/Win10 que Win7 no tiene
- [ ] Esto se resuelve en el **binding (Fase 4)**, no en los fixups
- [ ] Pero hay que **medirlo**: contar cuántos imports de las DLLs de Win11 no resuelven → alimenta el
	  backlog de la Fase 4

✅ **Criterio de salida:** la app arranca con ISO de Win11 y el alpha mask, el titlebar y el input de
WinUI funcionan (verificado visualmente). Con ISO de Win10, todo sigue igual. **Ningún fixup queda
sin validación de prólogo.**

---

## FASE 4 — Escalabilidad del binding 🟠 (6 días)

**Objetivo:** que resolver imports no sea un trabajo manual eternal. Es lo que permite soportar Win11
sin pelear con cada app.

### 4.1 El hoyo de negro actual
- `g_wxr_forced[]` = **149 entradas**, `strcmp` lineal, consultado 2–3 veces por cada función importada
- `g_wxr_apisib[]` = **4 entradas** manuales
- `g_wxr_classic[]` = 21 entradas en `wxractivation.inc`

### 4.2 Tabla de api-sets generada (1,5 días)
- [ ] `tools\gen_apisib.py`: analiza las DLLs de `<root>\Windows\System32` con *pefile*
	  (ya usado en `genordmap.py`)
- [ ] Detecta qué api-sets importan las DLLs de la imagen
- [ ] Para cada api-set,
- [ ] Para cada api-set, encuentra la DLL hermana que lo implementa (misma familia de prefijo)
- [ ] Genera `data\apisib.txt` → `gen\apisib.c`
- [ ] Mantener las 4 entradas manuales como **override** (son correcciones del autor)
- [ ] Beneficio: 4 → **cientos** de api-sets resueltos automáticamente
- [ ] Test: el conjunto de api-sets resueltos cubre ≥ 95% de los imports reales de la imagen

### 4.3 Tabla de "DLLs clásicas de Win7" generada (1 día)
- [ ] `g_wxr_classic[]` (21) → derivarla del conjunto real de exports que necesitan las DLLs de la imagen
- [ ] Cruzar: para cada símbolo que las DLLs de Win10 importan y que no existe en la DLL de Win7 →
      mapear a la alternativa de Win7
- [ ] Salida: `data\classic.txt` (curado) + verificación automática

### 4.4 Detectar imports no resueltos → actionable (2 días) ⭐
**Este es el mecanismo que convierte la tabla forzada en algo mantenible.**

- [ ] Hoy: import no implementado → **thunk de logging** (funciona, pero la app falla en runtime,
      tarde y sin contexto)
- [ ] Nuevo: al final del arranque, escribir un resumen:
      **"N imports bound to logging thunks"** + la lista completa
- [ ] `wxrsetup report-thunks` o un `thunks.log` por app
- [ ] CI: comparar contra un **golden file** → el CI falla si aparece un import nuevo no implementado
- [ ] Esto te dice **exactamente** qué añadir a `g_wxr_forced`, en vez de descubrirlo jugando con la app
- [ ] Nueva bandera en `environment.ini`: `WXR_REPORT_THUNKS=1` → **no cambia el comportamiento por
      defecto** (regla de oro)

### 4.5 `data\forced.txt` → tabla generada + overrides (1 día)
- [ ] Mismo patrón: archivo de datos curado + verificación automática
- [ ] CI falla si `data\forced.txt` nombra una función que `wxrsys` no exporta (error tipográfico)
- [ ] Corregir de paso el **duplicado `"CreateWindowExW"`** que hoy hay en `wxrldr.inc`

### 4.6 Búsqueda de símbolos en la capa (opcional, 0,5 día)
- [ ] `tools\symq.exe` y `tools\symname.exe` ya existen: Integrarlos para responder
      "¿qué export de `wxrsys` corresponde a esta función de Win10?" automáticamente

✅ **Criterio de salida:** el CI detecta imports nuevos sin implementar; la tabla de api-sets cubre
automáticamente las DLLs de Win11; `forced.txt` y `classic.txt` verificables en CI.

---

## FASE 5 — Estructura del layer 🟡 (5 días)

**Objetivo:** que el proyecto se pueda hacer crecer sin dolor. Va **después** de tener tests.

### 5.1 Dividir los `.inc` (2 días)
**Hoy:** 32 `.inc` de 711 KB, todo recompila al tocar una línea, nada es testeable de forma aislada.

```
src\layer\
  wxrsys.c          # DllMain, exports, entrada
  wxr_internal.h    # prototipos compartidos
  ldr\    wxrldr.c  wxrpe.c  wxrbind.c  wxrthunk.c  wxrfixups.c
  pkg\     wxrpackage.c  wxrstorage.c
  shell\   wxrshell.c  wxrpump.c  wxrwindow.c
  api\     wxrntdll.c  wxrapisets.c  wxrcom.c  wxrmarshal.c  wxrwin8.c  wxractivation.c
  dx\      wxrdx.c  wxrcab.c
  input\   wxrinput.c  wxrgameinput.c  wxrgdk.c
```

- [ ] Empezar por los **5 más grandes**: `wxrshell.inc` (88 KB), `wxrdx.inc` (88 KB),
      `wxrldr.inc` (58 KB), `wxrpackage.inc` (52 KB), `wxrclasses.inc` (35 KB)
- [ ] Convertir `.inc` → `.c` + `.h` **de forma mecánica**: el contenido no cambia, solo la extensión
- [ ] Cada `.c` extraído es un **objeto MSBuild separado** → recompila solo lo tocado
- [ ] ⚠️ Los `.inc` incluidos en `wxrsys.vcxproj` **deben desaparecer de ahí** en el mismo commit
- [ ] ⚠️ Mantener el orden de inclusión determinista (el enlazado depende de él)

### 5.2 Encapsular el estado global (1,5 días)
- [ ] Hoy: globals dispersos (`g_wxr_forced`, `g_wxr_apisib`, `g_wxr_never`, `g_wxr_classic`,
      `g_w10_bth`, `g_w10_itemvt`, `g_root`, `g_user`, ...)
- [ ] Agruparlos en un `WXR_STATE` struct, con un acceso por contexto
- [ ] Efecto secundario: permite **tests unitarios** reales (arrancar con estado sintético)

### 5.3 Tablas de datos como recursos (1 día)
- [ ] `g_wxr_forced[]` (149), `g_wxr_classic[]` (21), `g_wxr_apisib[]` (4), `g_wxr_never[]` (15)
      → ficheros `data\*.txt` cargados en runtime (o generados a `.rc`/`.inc` en build)
- [ ] Beneficio: **editar una entrada no exige recompilar la capa** → iteración mucho más rápida
- [ ] El CI verifica que cada fichero es parseable y que no hay duplicados

### 5.4 Separar `src\layer` de `src\dcomp` y `src\rtstub` (0,5 día)
- [ ] `src\dcomp\gen\` = 1,15 MB de código generado commiteado
- [ ] Moverlo a un proyecto generado (`gen\comp_gen.vcxproj`) con salida a `$(OutDir)`, no al árbol de
      fuentes → diffs más limpios, y el generador se puede re-ejecutar sin ensuciar el repo

✅ **Criterio de salida:** `src\layer` son `.c`/`.h` (no `.inc`), cada módulo compila aislado, los datos
grandes están en ficheros, y el behaviour es idéntico (verificado por los tests de la Fase 1).

---

## FASE 6 — Rendimiento y limpieza 🟡 (3 días)

**Objetivo:** quitar el `fopen`/`fclose` por línea y hacer el binding más rápido. Todo **aditivo**, sin
cambiar semántica.

### 6.1 `slog()`: bufferizar (3 h) — el fix de mayor impacto/ratio ⭐
`wxrsys.c:38` — `slog()` hace `fopen`/`fclose` por cada línea. Con 40 000 líneas de log son 40 000
`fopen`+`fclose`. En el arranque de una app UWP, con muchos módulos, son miles de operaciones de disco.

- [ ] Buffer de 4–64 KB en memoria; flush por línea (necesario: el log se lee mientras la app crashea)
      o por buffer lleno
- [ ] `fopen` **una vez** al inicio, `fclose` al final
- [ ] ⚠️ **Preservar `GetLastError`**: el comentario del código dice que `fopen` en modo *append* fija
      `ERROR_ALREADY_EXISTS`, lo que rompía la detección de "no encontrado" de `CreateStateSubcontainer`
      (los contenedores de `ApplicationData` de Clock). **El fix debe mantener ese invariante.**
- [ ] Test: verificar que `GetLastError` sigue igual tras `slog()`

### 6.2 Hash table para `g_wxr_forced` (2 h)
- [ ] Reemplazar el `strcmp` lineal por tabla hash (FNV-1a, power-of-two, sin dependencias)
- [ ] Verificar: el duplicado `"CreateWindowExW"` (líneas 42 y 44) desaparece
- [ ] Test: el **conjunto** de nombres resueltos es idéntico antes y después (comparación de conjuntos,
      **no** de orden)

### 6.3 Cachear `wxr_ordmap` y `wxr_find_file` (1 día)
- [ ] `wxr_ordmap()` abre y parsea un fichero de texto por cada import ordinal → cachear por DLL
- [ ] `wxr_find_file()` recorre `g_ent[]` (24 entradas) con un `GetFileAttributesW` cada uno →
      cachear el resultado por ruta
- [ ] Ambos en un mapa simple con **límite de tamaño**

### 6.4 Cache de resolución de imports (0,5 día)
- [ ] Muchos módulos importan las mismas 200 funciones de `api-ms-win-core-*` → cachear `(DLL, función)`
      → dirección
- [ ] Invalidación: por **proceso**, no global

### 6.5 Eliminar la lista duplicada de targets (1 h)
Hoy está en tres sitios del `build.ps1` (línea 15, 29 y los `-contains`).
- [ ] Definirla una vez y derivar todo lo demás
- [ ] Validar los targets contra la lista y fallar con mensaje claro ante un typo

✅ **Criterio de salida:** tiempo de arranque medido antes/después, log con ~90% menos syscalls de I/O,
comportamiento idéntico verificado por test.

---

## FASE 7 — Seguridad del broker y modos de ejecución 🟡 (3 días)

**Objetivo:** endurecer el arranque sin cambiar la funcionalidad.

### 7.1 El broker (1,5 días)
`src\broker\wxrsvc.c` — endpoint named-pipe, trae el registrador CoreMessaging.
- [ ] Auditar la **ACL del named pipe**: solo el usuario actual y `SYSTEM`
- [ ] **Autenticación del cliente**: hoy el pipe es local; verificar que un proceso de otro usuario
      no puede enviar comandos `activate`
- [ ] **Validación del payload**: el protocolo `activate\t<AUMID>\t<args>` acepta texto libre del
      cliente → validar el AUMID contra un patrón estricto y acotar la longitud
- [ ] **Timeout y límite de conexiones** → un cliente colgado no puede tumbar el broker
- [ ] Flag `WXR_BROKER_STRICT=1` para el modo endurecido (default: actual)

### 7.2 Modos de ejecución (1 día)
- [ ] `environment.ini` → `WXR_MODE=` con valores `compat` (actual, default) / `strict`
- [ ] `compat` = hoy. `strict` = Valida AUMID, rechaza imports no resueltos en vez de thunkearlos,
      aplica **todos** los fixups validados y falla si alguno no cuadra
- [ ] Es el interruptor de seguridad que permite usar WXR en un entorno hostil sin romper el
      comportamiento actual

### 7.3 Superficie de inyección (0,5 día)
- [ ] Documentar exactamente qué se inyecta, dónde y con qué permisos
- [ ] Verificar que no queda nada de `dxgi`/`d3d` original colándose en procesos de terceros

✅ **Criterio de salida:** el pipe no es accesible cross-user, el payload se valida, existe un modo
estricto con flag y rollback documentado.

---

## FASE 8 — Interfaz gráfica nueva: instalar, quitar, ejecutar, accesos directos 🟢 (8 días) ⭐

> **Requisito explícito del mantenedor:**
> La UI actual (`src\installer\WxrInstaller\`, .NET 3.5) **funciona y NO se toca**. Es el asistente de
> **instalación** y sigue igual.
> Lo que hoy **no existe** es una interfaz para **gestionar** apps ya instaladas: instalarlas, quitarlas,
> ejecutarlas y crear accesos directos — hoy todo eso es 100% CMD.
> Esta fase construye **una aplicación nueva y separada** que conduce el CLI existente.

### 8.0 Restricciones de diseño (no negociables)
- [ ] **No tocar** `src\installer\WxrInstaller\Main.cs` ni su `.csproj`
- [ ] **No reimplementar** lógica de negocio: todo pasa por `wxrsetup.exe` / `wxrpkg.exe` / `wxr.exe`
- [ ] El CLI sigue siendo la fuente de verdad y usable por sí solo
- [ ] Debe funcionar en **Windows 7 SP1 x64** (la máquina destino) → **.NET Framework 3.5**,
      WinForms o WPF, **sin** dependencias de Win8+ (`Microsoft.Windows.Themes`, `System.Windows.Forms`
      de .NET 4.x, etc. → no disponibles en Win7 sin un paquete extra)
- [ ] Ningún requisito de red en el arranque
- [ ] Todo el trabajo pesado (extracción de ISO, instalación de paquetes) va en un **proceso hijo** →
      la UI no se congela y puede mostrar progreso real

### 8.1 Decisión de stack (1 día) — **decisión de arquitectura, se resuelve en esta fase**
Comparar y elegir, documentando el porqué:

| Opción | A favor | En contra |
|---|---|---|
| **A. .NET Framework 3.5 + WinForms** | Idéntico a la UI existente → coherencia visual y de stack; funciona en Win7 sin más | Descartada si requiere *features* de .NET 4.x |
| **B. .NET Framework 4.x + WinForms** | APIs modernas (`Task`, `async`, `IProgress<T>`), `Process` con redirección Asíncrona | Win7 SP1 necesita .NET 4.x preinstalado o un *bootstrapper*; hay que redistribuirlo |
| **C. C/C++ nativo (MSVC)** | Cero dependencias, size mínimo, funciona en Win7 sin nada | Más trabajo, peor accesibilidad |

- [ ] **Recomendación: B** (`.NET Framework 4.8` + WinForms), **con un requisito explícito de .NET 4.x**
      documentado y **verificado** en la VM de Win7, o con *bootstrapper* de .NET si la VM no lo tiene.
      La UI existente es 3.5 porque es *setup*; la UI nueva es *uso diario* → puede y debe ser moderna.
- [ ] ⚠️ **Verificar en la VM de Win7** antes de comprometerse. Este es el **único** punto de la fase que
      puede cambiar de plan.
- [ ] Decisión **documentada en `docs\ui-decision.md`** con el razonamiento

### 8.2 Modelo de datos y capa de servicio (1 día)
- [ ] Los datos vienen de `wxrpkg list --json` (14 campos + `Dependencies` + `Users` + `Status`)
- [ ] **No** reimplementar el descubrimiento de apps: reutilizar el JSON
- [ ] Capa de servicio `WxrService` que encapsula las llamadas al CLI:
      `Inspect(iso)` · `Extract(iso, opts)` · `AddPackage(...)` · `RemovePackage(...)` ·
      `ListPackages(json)` · `Activate(aumid)` · `Sync()` · `CreateShortcut(...)`
- [ ] **Parser de salida robusto**: el CLI devuelve texto con `OK` / `WARN` / `FAIL` en stdout y
      errores en stderr → parseo tolerante, con timeout por proceso
- [ ] **Código de salida = verdad**: `inspect` devuelve `0` (OK) / `0`+WARN (plausible) / `1` (FAIL)
      → el modelo es *triestado*, no booleano

### 8.3 Ventana principal: lista de apps instaladas (1,5 días)
- [ ] Listado con: **icono**, nombre, editor, versión, arquitectura, si es framework, si está *staged*,
      y si tiene acceso directo
- [ ] Filtros: por nombre, por editor, por tipo (app / framework / resource / bundle), por estado
- [ ] Búsqueda incremental
- [ ] Estado vacío con texto útil ("No hay apps instaladas. Extrae una ISO o instala un .msix")
- [ ] **Iconos**: `wxr.exe` ya resuelve los iconos de los *resource packs* → reutilizar su lógica
      (`src\launcher\wxr.c` L64-80, `make_lnk`) en lugar de reimplementar la búsqueda
- [ ] Actualización tras cada operación (no un botón "refrescar" manual)

### 8.4 Acciones: instalar, quitar, ejecutar, acceso directo (2 días) ⭐
Este es el corazón de lo que el mantenedor pidió.

**Instalar una app**
- [ ] Desde **archivo `.msix`/`.appx`/`.msixbundle`/`.appxbundle`** local (drag & drop o botón)
- [ ] Desde **la Store** (`wxrpkg store <nombre>`) con las flags ya existentes:
      `--check` (simular), `--download-only`, `--force-update`
- [ ] Con **progreso real** leyendo la salida de `wxrpkg` (stdout con `--progress`)
- [ ] Manejo de **errores legibles**: dependencia ausente, versión de SO superior, paquete ya instalado
- [ ] `wxrpkg add` acepta `--dependency` → la UI debe **auto-resolver dependencias** leyendo
      `Dependencies` del JSON

**Quitar una app**
- [ ] `wxrpkg remove <pkg>` con diálogo de confirmación
- [ ] `--preserve-data`: la UI ofrece "conservar datos de la aplicación" como opción (por defecto sí)
- [ ] `--all-users`: preguntar si es solo para el usuario o para todos

**Ejecutar una app**
- [ ] `wxr.exe activate <AUMID>` → el launcher ya resuelve broker + CoreMessaging
- [ ] Doble clic en la lista = activar
- [ ] Si la app tiene varios `Application Id` (multi-AUMID) → un selector desplegable
- [ ] Mostrar el error real del broker si no arranca (hoy `wxr.exe` lo muestra por MessageBox;
      la UI debe capturarlo, no duplicar el MessageBox)

**Crear un acceso directo**
- [ ] Ya existe `make_lnk()` en `src\launcher\wxr.c` (L64-80) usando `IShellLinkW` + `IPersistFile`
- [ ] **Reutilizar ese binario**, no reimplementar la creación de `.lnk` en la UI
- [ ] Opciones: nombre del acceso directo, ubicación (Escritorio / Menú Inicio / subcarpeta),
      icono (del paquete o personalizado), argumentos, "abrir en una ventana maximized"
- [ ] El destino del `.lnk` es `wxr.exe activate <AUMID>` — se reutiliza el mecanismo existente
- [ ] Verificar que el `.lnk` aparece en el Menú Inicio bajo `WXR\<DisplayName>.lnk`
      (la ruta ya la usa `wxr.c` L154)
- [ ] Opción "crear para todas las apps" por lote

### 8.5 Extraer ISO / instalar la capa (1 día)
- [ ] Botón "Extraer de ISO": abre el diálogo de fichero → `wxrsetup inspect` → muestra el veredicto
      con el color correcto (verde OK / ámbar WARN / rojo FAIL) → si es WARN, ofrecer "extraer de todos
      modos" (el `anybuild=1` que ya emite `inspect`)
- [ ] `wxrsetup extract --iso <ruta> --root <root>` → progreso
- [ ] Botón "Instalar la capa" → `wxrsetup install-layer` / `install-setup`
- [ ] Respetar la UI existente: este flujo **no** la reemplaza, la complementa

### 8.6 Integración con el Menú Inicio y el escritorio (0,5 día)
- [ ] La UI crea atajos en `%APPDATA%\Microsoft\Windows\Start Menu\Programs\WXR\`
- [ ] Registro de la app en el Menú Inicio con su propio acceso directo
- [ ] Desinstalación: la UI debe quitar sus propios accesos directos (usando el `footprint()` que ya
      escribe en `wxr.c`)

### 8.7 Empaquetado de la UI nueva (0,5 día)
- [ ] La UI entra en `out\release\` **junto** a la UI existente (no la sustituye)
- [ ] `package.proj` se actualiza con la nueva copia (explícita, sin wildcard — por el motivo del `.pdb`
      ya documentado)
- [ ] El ZIP oficial incluye: `WxrInstaller.exe` (setup, intacto) + `WxrManager.exe` (la nueva)
- [ ] ⚠️ La UI nueva **no** debe arrastrar `.pdb` ni dependencias no declaradas

### 8.8 Pruebas manuales en Win7 (1 día)
- [ ] La UI arranca en Win7 SP1 sin instalar nada extra (o con el *bootstrapper* documentado)
- [ ] Instalar una app desde `.msix` → funciona
- [ ] Quitar la app → funciona
- [ ] Ejecutar la app → funciona
- [ ] Crear un acceso directo → aparece en el Menú Inicio → funciona al hacer clic
- [ ] Extraer una ISO de Win11 → funciona

✅ **Criterio de salida:** un usuario **sin usar la consola** puede instalar una app, ejecutarla,
quitarla y crearle un acceso directo. La UI del instalador existente sigue intacta y coexiste.

---

## FASE 9 — Release engineering, dependencias y licencias 🟢 (3 días)

**Objetivo:** un release reproducible, con licencias completas y sin pasos manuales.

### 9.1 Versionado (0,5 día)
- [ ] `VERSION` (fichero único) → `build.ps1` lo lee y lo inyecta en los binarios
- [ ] Hoy `layer.txt` dice *"WXR layer 0.2"* hardcodeado, y `wxrpkg.c:264` tiene `g_osver` hardcodeado
- [ ] `wxrsys.dll` exporta la versión → `wxr.exe --version`, `wxrsetup.exe --version`

### 9.2 Changelog y hashes (0,5 día)
- [ ] `CHANGELOG.md` generado de los commits (*conventional commits*)
- [ ] Publicar hashes **SHA-256** de los artefactos del release
- [ ] El `package.proj` genera `out\release\SHA256SUMS.txt`

### 9.3 SBOM y licencias (1 día)
- [ ] SBOM de las dependencias → trazabilidad
- [ ] Check automático de que **todas** las licencias de terceros viajan en el paquete:
  - [ ] `LICENSE` (MIT, raíz) ✅ ya existe
  - [ ] `src\wxrpkg\third_party\miniz\src\LICENSE` ✅
  - [ ] `src\wxrpkg\third_party\storelib\LICENSE` ✅
  - [ ] ⚠️ **wimlib** (`deps\toolchain\wimlib`) → binario externo, **no está en git**. Su licencia
        (**LGPL**) debe acompañar al paquete de `wxrsetup.exe` + `libwim.dll`.
        **Esto es un hueco legal real hoy**: `package.proj` copia `wxrsetup.exe` + `libwim-15.dll` +
        `data\` + `licenses\`, pero `deps\` está vacío en tu clon → **las licencias no se están copiando**.
        Verificar y arreglar en esta fase.
- [ ] `THIRD-PARTY-NOTICES.md` listando explícitamente miniz, storelib y wimlib
- [ ] Verificación automática en CI: cada binario del release tiene su licencia en `licenses\`

### 9.4 Reproducibilidad del build (0,5 día)
- [ ] `scripts\fetch-deps.ps1` descarga y verifica las dependencias (URL + SHA-256 fijado)
- [ ] Verificar que el generador de `dcomp` es determinista (test de la Fase 1.3)
- [ ] Doble build limpio → mismos hashes (o documentar las diferencias esperadas)

### 9.5 La documentación de la toolchain (0,5 día)
- [ ] El README dice *"Contributors fetch the dependencies themselves"* — sin script. Es una barrera de
      entrada real
- [ ] `scripts\fetch-deps.ps1`:
  - [ ] toolchain MSVC/VS → documentar la versión exacta y cómo instalarla
  - [ ] `deps\wimlib` → URL + SHA-256
  - [ ] `deps\winmd` desde la ISO → procedimiento
- [ ] Verificar el hash → build reproducible

✅ **Criterio de salida:** `git clone` + `fetch-deps.ps1` + `build.ps1` = binarios funcionales, sin
pasos manuales. Todas las licencias presentes. Hashes publicados.

---

## FASE 10 — Documentación técnica 🟢 (3 días)

**Objetivo:** que el proyecto sea mantenible por alguien que no seas tú, y formalizar el conocimiento
que está en tu cabeza y en los comentarios del código.

### 10.1 `docs\architecture.md` (0,5 día)
- [ ] Los 4 mecanismos: hook de `NtMapViewOfSection`, spoof de subsistema, reimplementación de
      DirectComposition, stubs WinRT
- [ ] El grafo de arranque: `wxr.exe` → broker (`wxrsvc.exe`) → capa (`wxrsys.dll`) → composición
- [ ] Diagrama de qué componente depende de cuál
- [ ] La tabla de VxKex: qué necesita WXR de VxKex exactamente, y por qué
- [ ] La sección *"Qué está acoplado a build"* (→ Fase 3)

### 10.2 `docs\loader.md` (0,5 día)
- [ ] La escalera de resolución de imports (`wxr_proc`) paso a paso
- [ ] El protocolo del hook de `NtMapViewOfSection` y los 3 patrones de prólogo
- [ ] La aritmética del RVA de 32 bits (`wxr_near_stub`) — la parte más delicada del proyecto
- [ ] TLS y `STATUS_IMAGE_NOT_AT_BASE`
- [ ] El formato de `data\ordmap\*.txt`

### 10.3 `docs\porting.md` (1 día) ← la más valuable para el objetivo
- [ ] Cómo soportar una ISO nueva, paso a paso:
  1. `wxrsetup inspect` → verificar el build
  2. `wxrsetup extract --any-build`
  3. Regenerar `data\files*.txt` (manifest por familia)
  4. Regenerar las tablas de fixups (`tools\gen_fixups.py`)
  5. Regenerar `data\ordmap\`
  6. Probar las apps de referencia
  7. Actualizar `docs\compat.md`
- [ ] Cómo **verificar** que un fixup aplicó: los mensajes de log exactos que mirar
- [ ] Qué hacer si un fixup **no** aplicó: la técnica de búsqueda por patrón

### 10.4 `docs\building.md` (0,5 día)
- [ ] Toolchain, flags, targets, qué hace cada uno
- [ ] Los generadores: qué entrada necesita cada uno y de dónde sale
- [ ] El empaquetado: qué hace `package.proj` y por qué es un `.proj` y no un `PostBuildEvent`
- [ ] Por qué el layer usa `.inc` (y por qué se va a dejar de usar → Fase 5)

### 10.5 `docs\ui.md` (0,5 día) — la documentación de la UI nueva
- [ ] Arquitectura de la UI nueva: `WxrService` → CLI → vista
- [ ] El contrato del CLI: comandos, flags, códigos de salida, formato de salida
- [ ] Cómo añadir una operación nueva a la UI (el punto de extensión)
- [ ] Los requisitos de runtime en Win7 y cómo se comprueban

### 10.6 `CONTRIBUTING.md` (0,5 día)
- [ ] Cómo compilar, cómo testear, cómo enviar un fixup de build
- [ ] La convención de commits
- [ ] El formato de la tabla de fixups (cómo añadir una entrada nueva)

✅ **Criterio de salida:** alguien que no seas tú puede clonar, compilar, testear, portar a una ISO
nueva y extender la UI siguiendo solo los docs.

---

## 4. Resumen ejecutivo

### 4.1 Tabla de fases

| Fase | Contenido | Esfuerzo | Riesgo | Rompe algo |
|---|---|---|---|---|
| 0 | Cimientos: tag, baseline, checklist de apps, snapshot | 1 | Bajo | No |
| 1 | CI + tests del loader + triaje de warnings | 4 | Bajo | No |
| 2 | ISO multi-versión (Win10 + Win11) | 5 | Bajo | No |
| 3 | Fixups multi-build (RVA → patrón) | 6 | **Medio** | No (degrada) |
| 4 | Escalabilidad del binding (api-sets, thunks, forced) | 6 | Bajo | No |
| 5 | Estructura: dividir `.inc`, encapsular estado | 5 | Medio | No (verificado) |
| 6 | Rendimiento (slog, hash, cachés) | 3 | Bajo | No |
| 7 | Seguridad del broker y modos de ejecución | 3 | Medio | No |
| 8 | **UI gráfica: instalar / quitar / ejecutar / accesos directos** | 8 | Bajo | No |
| 9 | Release engineering + deps + licencias | 3 | Bajo | No |
| 10 | Documentación técnica | 3 | Bajo | No |
| | **Total** | **≈ 47** | | |

### 4.2 La secuencia, y por qué

- **Fase 0 → 1** es la base: sin tests, todo lo demás es a ciegas.
- **Fase 2 → 3** van juntas porque **extraer la ISO es fácil; lo difícil es que la app funcione con
  esos binarios**. La Fase 3 es la que convierte "soporta Win11" en "Win11 funciona".
- **Fase 4** ataca el segundo cuello de botella: los imports. Sin api-sets generados, cada app nueva
  es una app nueva que depurar a mano.
- **Fases 5 y 6** son de *mantenibilidad* y solo tienen sentido **después** de tener la red de tests
  (Fase 1) que permite refactorizar sin miedo.
- **Fase 7** es transversal; puede empezar en cualquier momento, pero su flag hace que no bloquee.
- **Fase 8** (la UI) depende de tener un CLI **estable y verificado**: por eso va después de 2–7. Su
  trabajo real no es el *código* sino el **contrato**: la UI debe consumir el CLI, no duplicarlo.
- **Fases 9 y 10** cierran: un release publicable y mantenible sin el autor.

### 4.3 Los 3 hitos verificables del proyecto

| Hito | Fases | Qué se ve |
|---|---|---|
| **H1** — "Win11 se extrae y arranca" | 2, 3, 4 | Una app de Win11 arranca en Win7 con ISO de Win11 |
| **H2** — "Cualquier app UWP" | 3, 4, 5 | Una app desconocida (no de referencia) arranca sin depuración manual |
| **H3** — "Sin consola" | 8 | Un usuario instala, ejecuta y quita apps sin escribir un comando |

### 4.4 Riesgos principales y mitigación

| Riesgo | Impacto | Mitigación |
|---|---|---|
| Un fixup con RVA desalineado corrompe memoria | Crash / BSOD en Win7 | Fase 3.2 (validación de prólogo) **primero**; el CI lo bloquea (Fase 1.4) |
| Los bindings de Win11 no cubren lo que la app necesita | La app no arranca | Fase 4.4: contador de thunks + golden file en CI → dice exactamente qué falta |
| La UI nueva arrastra dependencias de Win8+ | La UI no arranca en Win7 | Fase 8.1: la decisión de stack **se verifica en la VM de Win7 antes de comprometerse** |
| Refactor del layer rompe algo silenciosamente | Regresión difícil de ver | Fase 1 antes de 5; cada `.inc`→`.c` es mecánico y verificado por test |
| El proyecto se estalla en alcance | No termina | Cada fase tiene criterio de salida verificable y es reversible con un tag |

### 4.5 Fuera de alcance (decidido explícitamente)

- **No** se reimplementa VxKex.
- **No** se toca la UI de instalación existente (`src\installer\WxrInstaller\`).
- **No** se sustituye el CLI por la UI: la UI lo conduce.
- **No** se soporta Win8/Win8.1 como destino (solo Win7 SP1 x64).
- **No** se soporta x86 ni ARM en esta hoja.
- **No** se migra a un toolchain distinto de MSVC.

---

## 5. Cómo se usa esta hoja

1. Al empezar una fase: se marca su casilla de entrada, se crea el tag de baseline, y se actualiza
   la sección 0.5 ("lo que ya está hecho").
2. Al cerrar una fase: se comprueba su **criterio de salida**, se documenta en `CHANGELOG.md`, y se
   actualiza la tabla 4.1.
3. Si una fase rompe algo: `git revert` al tag de la fase anterior → **rollback en minutos**.
4. Los *checkboxes* son la fuente de verdad del estado. Esta hoja se lee de arriba abajo.
