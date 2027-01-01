@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
rem Use this Visual Studio installation even when MSBuild starts outside a developer prompt.
set "VSROOT=%~1"
set "TREE=build\vs\x64\shaders"
if not exist "%VULKAN_SDK%\Bin\glslc.exe" (
    echo Install the Vulkan SDK and restart Visual Studio so VULKAN_SDK is available.
    exit /b 1
)
set "PATH=%SystemRoot%\System32;%SystemRoot%;%SystemRoot%\System32\WindowsPowerShell\v1.0;%VULKAN_SDK%\Bin"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "TOOLS=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "PATH=%TOOLS%\CMake\bin;%TOOLS%\Ninja;%PATH%"
cmake -S . -B "%TREE%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DTC_DEMO_EDITION=OFF || exit /b 1
cmake --build "%TREE%" --target windows_shaders --parallel 4 || exit /b 1
exit /b 0
