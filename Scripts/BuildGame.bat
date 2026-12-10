@echo off
rem Builds, cooks and packages Words We Never Said for Windows.
rem
rem   Scripts\BuildGame.bat [Development^|Shipping] [--clean]
rem
rem Development (default) keeps logging and the console for testing.
rem Shipping is the release build: no console, no logging, no debug files.
rem --clean rebuilds the code and recooks all content from scratch.
rem
rem Output:  Packaged\Win64-<Config>\   (git-ignored)
rem Log:     Packaged\Logs\BuildGame-Win64-<Config>.log
rem Engine:  %UE_ROOT%, default C:\Program Files\Epic Games\UE_5.8
rem
rem Close the editor first: it holds files the cooker needs.
rem Docs: Docs\Tech\Rendering-and-Builds.md
setlocal EnableDelayedExpansion

set CONFIG=Development
set CLEAN=
:args
if "%~1"=="" goto argsdone
if /I "%~1"=="Development" (set CONFIG=Development& shift & goto args)
if /I "%~1"=="Shipping" (set CONFIG=Shipping& shift & goto args)
if /I "%~1"=="--clean" (set CLEAN=-clean& shift & goto args)
echo Unknown argument: %~1 (use Development, Shipping or --clean)
exit /b 2
:argsdone

set PROJECT_DIR=%~dp0..
for %%I in ("%PROJECT_DIR%") do set PROJECT_DIR=%%~fI
set PROJECT=%PROJECT_DIR%\WordsWeNeverSaid.uproject
if "%UE_ROOT%"=="" set UE_ROOT=C:\Program Files\Epic Games\UE_5.8
set UAT=%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat

if not exist "%UAT%" (
    echo RunUAT not found at "%UAT%". Set UE_ROOT to your Unreal Engine 5.8 folder.
    exit /b 1
)
tasklist /FI "IMAGENAME eq UnrealEditor.exe" | find /I "UnrealEditor.exe" >nul
if not errorlevel 1 (
    echo Unreal Editor is running. Close it, then build again.
    exit /b 1
)

set OUT=%PROJECT_DIR%\Packaged\Win64-%CONFIG%
set LOG_DIR=%PROJECT_DIR%\Packaged\Logs
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set LOG=%LOG_DIR%\BuildGame-Win64-%CONFIG%.log
rem Keep UAT's own logs with ours (the engine folder may be read-only).
set uebp_EngineSavedFolder=%LOG_DIR%\UAT
set uebp_LogFolder=%LOG_DIR%\UAT
if not exist "%LOG_DIR%\UAT" mkdir "%LOG_DIR%\UAT"

set EXTRA=
if /I "%CONFIG%"=="Shipping" set EXTRA=-nodebuginfo

echo Building %CONFIG% for Windows -^> %OUT%
echo Log: %LOG%

call "%UAT%" BuildCookRun -project="%PROJECT%" -platform=Win64 -clientconfig=%CONFIG% ^
    -build -cook -stage -package -pak -iostore -compressed -prereqs ^
    -archive -archivedirectory="%OUT%" -unattended -utf8output -nop4 %CLEAN% %EXTRA% > "%LOG%" 2>&1
set STATUS=%ERRORLEVEL%

if not "%STATUS%"=="0" (
    echo BUILD FAILED ^(exit %STATUS%^). Last errors:
    findstr /C:"Error:" /C:"ERROR:" "%LOG%"
    exit /b %STATUS%
)

set ERRORS=0
for /f %%C in ('findstr /R /C:"LogCook.*Error:" /C:"PackagingResults.*Error:" "%LOG%" ^| find /C /V ""') do set ERRORS=%%C
echo Build succeeded with !ERRORS! cook errors.
echo Run it with: "%OUT%\WordsWeNeverSaid.exe"
if not "!ERRORS!"=="0" (
    echo Cook errors found; check them before sharing this build:
    findstr /R /C:"LogCook.*Error:" /C:"PackagingResults.*Error:" "%LOG%"
    exit /b 3
)
exit /b 0
