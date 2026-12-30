@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "PYTHONPATH="
set "PYTHONHOME="
set "PYLAUNCHER_ALLOW_INSTALL="
set "PYTHON_MANAGER_AUTOMATIC_INSTALL=false"
set "runtime=%TC_RELAY_PYTHON%"
if defined runtime goto run
if exist ".venv\Scripts\python.exe" set "runtime=.venv\Scripts\python.exe"
if defined runtime goto run
if exist "%LocalAppData%\Programs\Python\Python312\python.exe" set "runtime=%LocalAppData%\Programs\Python\Python312\python.exe"
if defined runtime goto run
if exist "%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe" set "runtime=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if defined runtime goto run
where.exe /q py.exe
if errorlevel 1 goto path
py -3.12 -B -E -c "import sys" >nul 2>nul
if errorlevel 1 goto other
py -3.12 -B -E launcher.py "%~1"
goto done
:other
py -3 -B -E launcher.py "%~1"
goto done
:path
for %%P in (python.exe) do set "runtime=%%~$PATH:P"
if not defined runtime goto missing
if /I "%runtime%"=="%LocalAppData%\Microsoft\WindowsApps\python.exe" goto missing
:run
"%runtime%" -B -E launcher.py "%~1"
:done
if not errorlevel 1 (
    popd
    exit /b 0
)
goto failed
:missing
echo No Python installation was found.
:failed
echo See README.md for Python 3.12 x64 or the Python 3.11+ virtual environment setup.
if /I not "%~1"=="--check" pause
popd
exit /b 1
