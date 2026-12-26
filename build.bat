@echo off
setlocal

set "REPO_ROOT=%~dp0"
if "%REPO_ROOT:~-1%"=="\" set "REPO_ROOT=%REPO_ROOT:~0,-1%"

if "%~1"=="" (
    echo Usage: build.bat ^<target-dir^> [make arguments...]
    echo   e.g. build.bat loader
    echo        build.bat apps\ls
    exit /b 1
)

set "TARGET=%~1"
set "TARGET=%TARGET:\=/%"
shift

set "MAKEARGS="
:collect
if "%~1"=="" goto run
set "MAKEARGS=%MAKEARGS% %1"
shift
goto collect

:run
docker image inspect libstm32-builder >nul 2>&1
if errorlevel 1 (
    echo [Docker] Building image libstm32-builder...
    docker build -t libstm32-builder "%REPO_ROOT%\stm32"
)

docker run --rm ^
    -v "%REPO_ROOT%\stm32:/libstm32:ro" ^
    -v "%REPO_ROOT%:/project" ^
    -e REPO_ROOT=/project ^
    -w "/project/%TARGET%" ^
    libstm32-builder make%MAKEARGS%
