@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem Build Pink Aura Wellness with MSVC for local Windows verification.
rem Run from a normal cmd/PowerShell; VsDevCmd is located automatically.
rem Dependencies are the MSYS2 UCRT64 libraries already used by the project.

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "MSYS=D:\msys64\msys64\ucrt64"
set "CIVET_SRC=%ROOT%\build-msys-release\_deps\civetweb-src"
set "CIVET_INC=%CIVET_SRC%\include"
set "CIVET_C=%CIVET_SRC%\src\civetweb.c"
set "OUT=%ROOT%\build-msvc"
set "SHIM=%OUT%\include"

if not exist "%CIVET_C%" (
  echo CivetWeb source not found at "%CIVET_C%".
  echo Run the CMake build once to fetch CivetWeb, then retry.
  exit /b 1
)

set "VSWHERE=C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo vswhere.exe not found. Install Visual Studio Build Tools with the C workload.
  exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL (
  echo Visual Studio C++ build tools not found.
  exit /b 1
)

call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1

if not exist "%OUT%" mkdir "%OUT%"
if not exist "%SHIM%" mkdir "%SHIM%"
if exist "%OUT%\*.obj" del /Q "%OUT%\*.obj"

for %%d in (openssl json-c curl) do (
  if not exist "%SHIM%\%%d" mkdir "%SHIM%\%%d"
  xcopy /E /I /Y /Q "%MSYS%\include\%%d\*.h" "%SHIM%\%%d\" >nul
)
copy /Y "%MSYS%\include\libpq-fe.h" "%SHIM%\" >nul
copy /Y "%MSYS%\include\postgres_ext.h" "%SHIM%\" >nul
copy /Y "%MSYS%\include\pg_config.h" "%SHIM%\" >nul 2>nul
copy /Y "%MSYS%\include\pg_config_manual.h" "%SHIM%\" >nul 2>nul
copy /Y "%MSYS%\include\argon2.h" "%SHIM%\" >nul

echo [1/4] Compiling CivetWeb...
cl /nologo /c /TC /O2 /W0 /D_CRT_SECURE_NO_WARNINGS /DNO_SSL /DUSE_IPV6 /DUSE_STACK_SIZE=102400 /I "%CIVET_INC%" /Fo"%OUT%\civetweb.obj" "%CIVET_C%"
if errorlevel 1 exit /b 1

echo [2/4] Compiling Pink Aura Wellness...
for %%f in ("%ROOT%\src\*.c") do (
  cl /nologo /c /TC /O2 /W0 /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_DEPRECATE /D_POSIX_C_SOURCE=200809L /I "%SHIM%" /I "%ROOT%\src" /I "%CIVET_INC%" /Fo"%OUT%\%%~nf.obj" "%%f"
  if errorlevel 1 exit /b 1
)
for %%f in ("%ROOT%\src\util\*.c") do (
  cl /nologo /c /TC /O2 /W0 /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_DEPRECATE /D_POSIX_C_SOURCE=200809L /I "%SHIM%" /I "%ROOT%\src" /I "%CIVET_INC%" /Fo"%OUT%\%%~nf.obj" "%%f"
  if errorlevel 1 exit /b 1
)

echo [3/4] Linking...
link /nologo /OUT:"%OUT%\crosscart-api.exe" /SUBSYSTEM:CONSOLE "%OUT%\*.obj" "%MSYS%\lib\libpq.dll.a" "%MSYS%\lib\libjson-c.dll.a" "%MSYS%\lib\libargon2.dll.a" "%MSYS%\lib\libcrypto.dll.a" "%MSYS%\lib\libcurl.dll.a" ws2_32.lib advapi32.lib
if errorlevel 1 exit /b 1

echo [4/4] Done: %OUT%\crosscart-api.exe
echo Add "%MSYS%\bin" to PATH before running so the dependency DLLs resolve.
endlocal
