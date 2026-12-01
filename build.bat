@echo off
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo vswhere.exe not found. Install Visual Studio with the C++ workload.
    exit /b 1
)

set "MSBUILD="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"

if not defined MSBUILD (
    echo MSBuild not found.
    exit /b 1
)

"%MSBUILD%" "%~dp0VoxelLife.vcxproj" /p:Configuration=%1 /p:Platform=x64 /m /v:minimal
if errorlevel 1 exit /b 1

echo.
echo Build finished: %~dp0bin\%1\VoxelLife.exe
