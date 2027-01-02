@echo off
rem Kerosene - the list of known bad files on real folders, threads and a broken server (blocklist_test.cpp says how).
rem
rem   Double-click, or run from a console: tests\blocklist\run-tests.cmd [a group]
rem
rem Everything happens in %TEMP%\kerosene-blocklist-test, with harmless files and a key that only the test has. Your game,
rem its mods folder and your settings are never touched, and nothing is asked of kerosene.gg.
setlocal EnableExtensions DisableDelayedExpansion
set "HERE=%~dp0"
set "RESULT=1"
rem The compiler, found as build.bat finds it.
where cl >nul 2>&1
if not errorlevel 1 goto have_cl
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto no_vswhere
setlocal EnableDelayedExpansion
for /f "usebackq delims=" %%I in (`""!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do if exist "%%I\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
endlocal & set "VCVARS=%VCVARS%"
:no_vswhere
if not defined VCVARS (
  echo Visual Studio's C++ compiler was not found. build.bat says what to install.
  goto done
)
call "%VCVARS%" >nul 2>&1
where cl >nul 2>&1
if errorlevel 1 (
  echo The Visual Studio tools loaded, but cl.exe is still not available.
  goto done
)
:have_cl
set "W=%TEMP%\kerosene-blocklist-test"
if exist "%W%" rd /s /q "\\?\%W%"
mkdir "%W%" 2>nul
cd /d "%HERE%..\.."
set "FLAGS=/nologo /std:c++17 /O2 /EHsc /MT /W3 /utf-8 /D_CRT_SECURE_NO_WARNINGS /Isdk\vicehook\inc /Isrc"
start "" /b cl %FLAGS% /LD /DBLOCKLIST_PLUGIN "/Fo%W%\p.obj" "/Fe%W%\blocklist_plugin.dll" tests\blocklist\blocklist_test.cpp /link ws2_32.lib user32.lib >"%W%\p.log"
cl %FLAGS% /LD "/Fo%W%\d.obj" "/Fe%W%\dummy.dll" tests\blocklist\dummy.cpp >"%W%\d.log" || (type "%W%\d.log" & goto done)
cl %FLAGS% "/Fo%W%\t.obj" "/Fe%W%\blocklist_test.exe" tests\blocklist\blocklist_test.cpp /link ws2_32.lib user32.lib >"%W%\t.log" || (type "%W%\t.log" & goto done)
for /l %%I in (1,1,60) do if not exist "%W%\blocklist_plugin.dll" ping -n 2 127.0.0.1 >nul
if not exist "%W%\blocklist_plugin.dll" (type "%W%\p.log" & goto done)
rem A server with a certificate nobody trusts, if there is Python and OpenSSL for it (else that one case is skipped). It ends by itself.
set "BLOCKLIST_TLS_PORT="
where python >nul 2>&1 && where openssl >nul 2>&1 && start "" /b python tests\blocklist\tls_server.py "%W%" >nul 2>&1
for /l %%I in (1,1,8) do if not exist "%W%\port.txt" ping -n 2 127.0.0.1 >nul
if exist "%W%\port.txt" set /p BLOCKLIST_TLS_PORT=<"%W%\port.txt"
"%W%\blocklist_test.exe" %*
set "RESULT=%ERRORLEVEL%"
>"%W%\stop" echo.
:done
if "%~1"=="" if not defined KEROSENE_NO_PAUSE pause
exit /b %RESULT%
