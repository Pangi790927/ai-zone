@echo off
rem Builds the viewer on Windows: sets MSVC's environment, makes the build folders, then runs
rem make with what it was given. A double-click works too. 14-11-2026
set VS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build\win\imgui mkdir build\win\imgui
make %*
