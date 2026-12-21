@echo off
rem FURVERTS setup. Reads colours and face textures from YOUR copy of the game and saves them for the mod.
rem It never changes the game's files.
setlocal
cd /d "%~dp0"
set "DATA=%LOCALAPPDATA%\VODKA\plugins\Kerosene\addons\lee.furry"
set "TOOLS=%~dp0tools"
if not exist "%TOOLS%\palette.py" set "TOOLS=%~dp0src"
if not exist "%LOCALAPPDATA%\VODKA\plugins\" (
    echo VODKA was not found in %LOCALAPPDATA%\VODKA. Install VODKA, VISE and Kerosene first.
    goto fail
)
set "PY="
where py >nul 2>&1 && set "PY=py -3"
if not defined PY where python >nul 2>&1 && set "PY=python"
if not defined PY (
    echo Python 3 was not found. Get it from python.org, then run this again.
    goto fail
)
set "GAME=%~1"
if not defined GAME set /p "GAME=Paste the folder that has game_scarlett_master.exe in it: "
if not defined GAME goto fail
set "GAME=%GAME:"=%"
if not exist "%GAME%\game_scarlett_master.exe" (
    echo game_scarlett_master.exe is not in "%GAME%".
    goto fail
)
echo Getting the tools...
if not exist ".venv\Scripts\python.exe" %PY% -m venv .venv || goto fail
".venv\Scripts\python.exe" -m pip install --quiet --disable-pip-version-check vicerpf==0.9.2 Pillow || goto fail
if not exist "%DATA%" mkdir "%DATA%"
echo Reading the colours...
".venv\Scripts\python.exe" -B "%TOOLS%\palette.py" "%GAME%" "%DATA%" || goto fail
echo Reading the face textures and fur strands...
".venv\Scripts\python.exe" -B "%TOOLS%\regions\prepare.py" "%GAME%" "%DATA%\regions-080" || goto fail
echo.
echo Done. Start the game through VODKA.
if "%~1"=="" pause
exit /b 0
:fail
echo.
echo Setup did not finish.
if "%~1"=="" pause
exit /b 1
