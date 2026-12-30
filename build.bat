@echo off
setlocal
set "PATH=%SystemRoot%\System32;%SystemRoot%;%SystemRoot%\System32\WindowsPowerShell\v1.0;%VULKAN_SDK%\Bin"
cd /d "%~dp0"
set "CONFIG=%~1"
if not defined CONFIG set "CONFIG=Release"
set "TREE=build\%CONFIG%"
set "EDITION=OFF"
if /I "%CONFIG%"=="Demo" (
    set "CONFIG=Release"
    set "EDITION=ON"
)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT goto :missing
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "CMAKETOOLS=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%CMAKETOOLS%\CMake\bin;%CMAKETOOLS%\Ninja;%PATH%"
set "TESTS="
if /I "%~2"=="test" set "TESTS=-DBUILD_TESTING=ON"
cmake -S . -B "%TREE%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% -DTC_DEMO_EDITION=%EDITION% %TESTS% || exit /b 1
cmake --build "%TREE%" --parallel 8 || exit /b 1
if /I "%~2"=="test" (
    ctest --test-dir "%TREE%" --output-on-failure || exit /b 1
)
exit /b 0
:missing
echo Install Visual Studio with Desktop development with C++ and CMake tools.
exit /b 1
