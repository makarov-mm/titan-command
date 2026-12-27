@echo off
setlocal
cd /d "%~dp0"
if not exist "build\Release\bin\TitanCommand.exe" (
    call build.bat Release || exit /b 1
)
"build\Release\bin\TitanCommand.exe" %*
