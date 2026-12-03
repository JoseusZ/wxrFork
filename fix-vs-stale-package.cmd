@echo off
REM ============================================================================
REM  fix-vs-stale-package.cmd
REM
REM  Repairs the Visual Studio error:
REM
REM    MSB4025: No se pudo cargar el archivo del proyecto.
REM    No se pudo encontrar el archivo '...\WxrFork0\src\package\package.vcxproj'.
REM
REM  WHY
REM  During the Phase 0 packaging re-architecture the packaging project was first
REM  written as a Utility-type .vcxproj (src\package\package.vcxproj) and later
REM  replaced by src\package\package.proj, which wxrpkg.vcxproj invokes with an
REM  <MSBuild .../> task.  Visual Studio cached the OLD project name in its
REM  solution-state cache (.vs\WxrFork0.slnx\v18\.suo) and keeps trying to load
REM  that phantom .vcxproj on every solution load.
REM
REM  package.vcxproj does not exist (and never existed in the upstream tree) - the
REM  project list in WxrFork0.slnx is correct and needs no change.  Only the
REM  cache is stale.
REM
REM  WHAT THIS DOES
REM  1. Asks Visual Studio to close (it flushes its caches on the way out).
REM  2. Deletes the stale solution cache: .vs\WxrFork0.slnx\  (VS recreates it).
REM  3. Reopens WxrFork0.slnx.
REM
REM  The .vs\ folder is git-ignored and holds only IDE state (window layout,
REM  breakpoints, MRU, browse cache).  Nothing in it is part of the project.
REM ============================================================================

setlocal

set "ROOT=%~dp0"
set "SLNX=%ROOT%WxrFork0.slnx"
set "VSDIR=%ROOT%.vs\WxrFork0.slnx"

echo.
echo === Closing Visual Studio ===
tasklist /FI "IMAGENAME eq devenv.exe" 2>nul | find /I "devenv.exe" >nul
if errorlevel 1 (
	echo     Visual Studio is not running.
) else (
	echo     Asking Visual Studio to close...
	taskkill /IM devenv.exe >nul 2>&1
	rem give it a moment to flush its caches and release the files
	for /L %%i in (1,1,20) do (
		tasklist /FI "IMAGENAME eq devenv.exe" 2>nul | find /I "devenv.exe" >nul
		if errorlevel 1 goto :closed
		ping -n 2 127.0.0.1 >nul
	)
	echo     Visual Studio did not close; forcing.
	taskkill /F /IM devenv.exe >nul 2>&1
	ping -n 3 127.0.0.1 >nul
)
:closed
echo     Done.

echo.
echo === Removing the stale Visual Studio solution cache ===
if exist "%VSDIR%" (
	rmdir /S /Q "%VSDIR%"
	if exist "%VSDIR%" (
		echo     WARNING: could not fully remove "%VSDIR%".
		echo     Close any Explorer window showing it and try again.
	) else (
		echo     Removed "%VSDIR%".
	)
) else (
	echo     Nothing to remove.
)

echo.
echo === Reopening the solution ===
start "" "%SLNX%"
echo     "%SLNX%" opened.

echo.
echo === Verifying the build still works ===
where msbuild >nul 2>&1
if errorlevel 1 (
	echo     MSBuild is not on PATH; build from Visual Studio instead.
) else (
	msbuild "%SLNX%" /t:Build /p:Configuration=Retail /p:Platform=x64 /v:m /nologo
	if errorlevel 1 (
		echo     BUILD FAILED - see the errors above.
	) else (
		echo     BUILD OK.
	)
)

echo.
pause
endlocal
