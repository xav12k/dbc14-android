@echo off
setlocal
if not exist "%~dp0Don Bradman Cricket 14 Launcher.exe" (
    echo Le lanceur Don Bradman Cricket 14 est introuvable.
    pause
    exit /b 1
)
start "Don Bradman Cricket 14 PC Launcher" "%~dp0Don Bradman Cricket 14 Launcher.exe"
