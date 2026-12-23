@echo off
setlocal
cd /d "%~dp0"
cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64 || goto fail
cmake --build build-win --config Release --parallel 3 || goto fail
ctest --test-dir build-win -C Release --output-on-failure || goto fail
set "plug=build-win\NeedSpace_artefacts\Release\VST3\I Need My Space.vst3"
if not exist "%plug%\Contents\x86_64-win\I Need My Space.vst3" goto fail
xcopy /I /E /Y "%plug%" "Output\I Need My Space.vst3" || goto fail
echo Build complete. See Output.
pause
exit /b 0
:fail
echo Build failed. See messages above.
pause
exit /b 1
