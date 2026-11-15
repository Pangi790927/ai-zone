@echo off
rem Configures and builds the Zero Hour game binary only (no tools, no base Generals), x86.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" amd64_x86 || exit /b 1
cd /d C:\Users\apangratie\workspace\remote_repos\GeneralsGameCode || exit /b 1
where cmake
cmake --version
cmake --preset win32 -DRTS_BUILD_GENERALS=OFF -DRTS_BUILD_ZEROHOUR_TOOLS=OFF -DRTS_BUILD_CORE_TOOLS=OFF || exit /b 2
cmake --build build/win32 --config Release --target z_generals || exit /b 3
echo BUILD_OK
