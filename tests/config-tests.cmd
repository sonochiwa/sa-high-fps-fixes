@echo off
setlocal
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x86" call :setup || exit /b 1
pushd "%~dp0.."
if not exist build\config-tests mkdir build\config-tests
pushd src
rc /nologo /fo ..\build\config-tests\defaults.res HighFpsFixes.rc || exit /b 1
popd
pushd build\config-tests
cl /nologo /std:c++17 /EHsc /DUNICODE /DNOMINMAX /I..\..\tests\stubs /I..\..\src ..\..\tests\config_tests.cpp ^
 ..\..\src\core\config.cpp ..\..\src\core\timestep.cpp ^
 ..\..\src\core\log.cpp defaults.res /Fe:config-tests.exe /link /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" || exit /b 1
config-tests.exe ..\..\Config\HighFpsFixes.ini ^
 ..\..\Config\locales\ru\HighFpsFixes.ini ..\..\Config\locales\pt-BR\HighFpsFixes.ini
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /DUNICODE /DNOMINMAX /I..\..\src ..\..\tests\patch_tests.cpp ^
 ..\..\src\core\patch.cpp ..\..\src\core\conflicts.cpp ..\..\src\core\log.cpp /Fe:ownership-tests.exe /link /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" || exit /b 1
ownership-tests.exe || exit /b 1
cl /nologo /std:c++17 /EHsc /DUNICODE /DNOMINMAX /I..\..\src ..\..\tests\door_tests.cpp ^
 ..\..\src\vehicles\doors.cpp /Fe:door-tests.exe /link /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" || exit /b 1
for %%i in (0 1 2 3 4 5) do (
    door-tests.exe %%i || exit /b 1
)
echo Door, ladder and chassis conflicts passed.
cl /nologo /std:c++17 /EHsc /DUNICODE /DNOMINMAX /I..\..\src ..\..\tests\wheel_tests.cpp ^
 ..\..\src\vehicles\wheels.cpp /Fe:wheel-tests.exe /link /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" || exit /b 1
wheel-tests.exe || exit /b 1
echo Wheel friction relocation checks passed.
cl /nologo /std:c++17 /EHsc /DUNICODE /DNOMINMAX /I..\..\src ..\..\tests\car_control_tests.cpp ^
 ..\..\src\vehicles\roof_rocking.cpp /Fe:car-control-tests.exe /link /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" || exit /b 1
car-control-tests.exe 0 || exit /b 1
car-control-tests.exe 1 || exit /b 1
echo Shared automobile control checks passed.
cl /nologo /std:c++17 /EHsc /DUNICODE /DNOMINMAX /I..\..\src /I..\..\vendor\minhook\include ^
 ..\..\tests\frame_hook_tests.cpp ..\..\src\game\frame_hook.cpp ..\..\src\core\fixes.cpp ^
 /Fe:frame-tests.exe /link /OPT:NOICF /MANIFEST:EMBED /MANIFESTUAC:"level='asInvoker' uiAccess='false'" || exit /b 1
frame-tests.exe || exit /b 1
frame-tests.exe fallback || exit /b 1
echo Game-thread startup and callback limits passed.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ..\..\tests\measurement-tests.ps1
set "result=%errorlevel%"
popd
popd
exit /b %result%

:setup
set "VSROOT="
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars32.bat" >nul
exit /b %errorlevel%
