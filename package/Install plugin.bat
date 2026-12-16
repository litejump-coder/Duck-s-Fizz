@echo off
rem Copies Duck's Fizz Tap into the standard VST3 folder, where Cubase looks for plugins.
rem It asks Windows for permission first, because that folder is protected.

net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set "SRC=%~dp0Ducks Fizz Tap.vst3"
set "DEST=%CommonProgramFiles%\VST3\Ducks Fizz Tap.vst3"

if not exist "%SRC%" (
    echo Could not find "Ducks Fizz Tap.vst3" next to this file.
    pause
    exit /b 1
)

if exist "%DEST%" rmdir /s /q "%DEST%"
xcopy "%SRC%" "%DEST%\" /e /i /q /y >nul

if exist "%DEST%" (
    echo.
    echo Done. Duck's Fizz Tap is installed in:
    echo   %DEST%
    echo.
    echo Restart Cubase, or use Studio ^> VST Plug-in Manager ^> Rescan.
) else (
    echo Something went wrong: the plugin was not copied.
)
echo.
pause
