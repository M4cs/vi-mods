@echo off
cd /d "%~dp0"
if not defined VSCMD_VER call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
set opts=/nologo /std:c++20 /EHsc /O2 /MT /utf-8 /W3
cl %opts% /LD studio.cpp /Fe:studio.dll || exit /b 1
if "%1"=="studio" exit /b 0
cmake -S ..\.. -B ..\..\build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build ..\..\build --config Release --target ScooterPreview Coastline || exit /b 1
cl %opts% /DCHECK preview.cpp /Fe:Test.exe || exit /b 1
cd assets
..\Test.exe
