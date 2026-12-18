@echo off
setlocal

if not exist "%~dp0dbc14.exe" (
    echo Don Bradman Cricket 14 executable not found beside this launcher.
    pause
    exit /b 1
)

pushd "%~dp0"
"%~dp0dbc14.exe" --gpu_plugin=xenos --input_backend=sdl --hid_mappings_file="%~dp0gamecontrollerdb.txt" --user_data_root="%~dp0user_data"
set "RESULT=%ERRORLEVEL%"
popd
if not "%RESULT%"=="0" pause
exit /b %RESULT%
