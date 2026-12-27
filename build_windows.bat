@echo off
cd /d "%~dp0"
where cmake >nul 2>nul || (echo CMake was not found. Please install it first - see README. & pause & exit /b 1)
where git >nul 2>nul || (echo Git was not found. Please install it first - see README. & pause & exit /b 1)
cmake -S . -B build || goto :fail
cmake --build build --config Release --parallel || goto :fail
echo.
echo DONE. Copy the folder  build\VST3\Release\MothuraVocal.vst3
echo to                    C:\Program Files\Common Files\VST3
explorer build\VST3\Release
pause
exit /b 0
:fail
echo.
echo BUILD FAILED. Please copy the error text above and send it back.
pause
exit /b 1
