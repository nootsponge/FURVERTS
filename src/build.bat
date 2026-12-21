@echo off
rem FURVERTS - build.bat
rem Double-click (or run from an x64 Native Tools Command Prompt).
rem Needs Visual Studio C++ and Rust. Builds FURVERTS.asi next to this file. Then copy it to the VODKA plugins folder
rem beside Kerosene.asi: %%LOCALAPPDATA%%\VODKA\plugins\
setlocal
cd /d "%~dp0"
if "%~1"=="" set "PAUSE_AT_END=1"

rem Find the MSVC compiler (from VS prompt, or found with vswhere).
where cl >nul 2>&1 && goto have_cl
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto no_vswhere
setlocal EnableDelayedExpansion
for /f "usebackq delims=" %%I in (`""!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do if exist "%%I\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
endlocal & set "VCVARS=%VCVARS%"
:no_vswhere
if not defined VCVARS (
    echo Visual Studio C++ not found.
    echo Install "Desktop development with C++" from the Visual Studio Installer,
    echo or run this from an x64 Native Tools Command Prompt.
    goto fail
)
call "%VCVARS%" >nul
where cl >nul 2>&1 || (echo cl.exe still not found after VCVARS. & goto fail)
:have_cl

rem Paths relative to this script's folder (src\).
rem Kerosene addon API 1.3 (Kerosene 0.13.5+), copied from github.com/ACDevkit/Kerosene include\.
set "KEROINC=%~dp0sdk"
set "VHSDK=%~dp0sdk\vicehook"

if not exist "%KEROINC%\kerosene_addon.h" (
    echo Can't find %KEROINC%\kerosene_addon.h
    echo Copy include\kerosene_addon.h from Kerosene 0.13.5 or later into src\sdk\.
    goto fail
)
if not exist "%VHSDK%\inc\natives.h" (
    echo Can't find %VHSDK%\inc\natives.h
    goto fail
)

rem ViceHook.lib: build from the export list if not pre-built.
set "VHLIBDIR="
if exist "%VHSDK%\ViceHook.lib"      set "VHLIBDIR=%VHSDK%"
if exist "%VHSDK%\lib\ViceHook.lib"  set "VHLIBDIR=%VHSDK%\lib"
if defined VHLIBDIR goto have_lib
lib /nologo /machine:x64 /def:"%VHSDK%\ViceHook.def" /out:ViceHook.lib >nul || goto fail
set "VHLIBDIR=%CD%"
:have_lib

rem The first-start setup (prepare\), a Rust library that reads the player's own game.
where cargo >nul 2>&1 || set "PATH=%PATH%;%USERPROFILE%\.cargo\bin"
where cargo >nul 2>&1 || (echo Rust not found. Get it from https://rustup.rs & goto fail)
set "CARGO_TARGET_DIR=%CD%\.tools\rust"
rem No folder names of this PC in the finished file.
set "RUSTFLAGS=-C target-feature=+crt-static --remap-path-prefix=%USERPROFILE%=~ --remap-path-prefix=%CD%=."
cargo build --release --quiet --lib --manifest-path prepare\Cargo.toml || goto fail
set "SETUPLIB=%CARGO_TARGET_DIR%\release\furverts_prepare.lib"
set "SETUPLIBS=ntdll.lib userenv.lib ws2_32.lib dbghelp.lib synchronization.lib"

if /i "%~1"=="--test" (
    cl /nologo /std:c++17 /O2 /EHsc /MT /utf-8 /D_CRT_SECURE_NO_WARNINGS /I"%KEROINC%" /I"%VHSDK%\inc" studio_test.cpp user32.lib "%SETUPLIB%" %SETUPLIBS% || goto fail
    .\studio_test.exe || goto fail
    del studio_test.obj studio_test.exe studio_test.exp studio_test.lib ViceHook.exp ViceHook.lib 2>nul
    goto done
)
rc /nologo furverts.rc || goto fail
cl /nologo /std:c++17 /O2 /EHsc /MT /LD /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
   /I"%KEROINC%" /I"%VHSDK%\inc" ^
   furverts.cpp furverts.res /Fe:FURVERTS.asi /link /NOLOGO /LIBPATH:"%VHLIBDIR%" ViceHook.lib user32.lib "%SETUPLIB%" %SETUPLIBS%
if errorlevel 1 goto fail

del furverts.obj furverts.res FURVERTS.exp FURVERTS.lib ViceHook.lib ViceHook.exp 2>nul
echo.
echo Built FURVERTS.asi
echo Copy it to: %%LOCALAPPDATA%%\VODKA\plugins\
goto done

:fail
echo Build stopped.
set "FAILED=1"
:done
if defined PAUSE_AT_END pause
if defined FAILED exit /b 1
exit /b 0
