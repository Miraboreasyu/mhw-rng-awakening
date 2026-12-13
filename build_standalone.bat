@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto :usage
if not "%~1"=="" if /i not "%~1"=="--test" goto :usage
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo Run this script in the x64 Native Tools Command Prompt for VS 2022. 1>&2
    exit /b 2
)

pushd "%~dp0" || exit /b 1
if not exist build\standalone\obj\ mkdir build\standalone\obj
if not exist build\standalone\obj\ goto :fail
set "cc=/nologo /std:c++17 /utf-8 /O2 /GL /MT /EHsc /GR- /W4 /Iinclude /Fobuild\standalone\obj\"
set "cc=%cc% /DWIN32 /DNDEBUG /D_WINDOWS /DNOMINMAX"
set "ld=/link /NOLOGO /MACHINE:X64 /OPT:REF /OPT:ICF /LTCG /INCREMENTAL:NO kernel32.lib"

cl %cc% /LD /Febuild\standalone\rng_awakening.dll ^
    src\plugin\entry.cpp src\plugin\rules.cpp ^
    src\cli\commands.cpp src\cli\ability_names.cpp src\cli\goal_input.cpp src\cli\completion.cpp ^
    src\game\smithy.cpp src\game\resources.cpp src\game\offers.cpp ^
    src\rng\round.cpp src\rng\callbacks.cpp src\rng\goal_adapter.cpp ^
    src\plan\planner.cpp %ld%
if errorlevel 1 goto :fail
if "%~1"=="" goto :done
if defined MHW_TEXT_BIN goto :fixture

echo MHW_TEXT_BIN is unset. Running only the game-independent planner tests.
cl %cc% /DAWAKENING_PLANNER_TEST_MAIN /Febuild\standalone\test_planner.exe ^
    tests\planner_tests.cpp src\plan\planner.cpp %ld%
if errorlevel 1 goto :fail
build\standalone\test_planner.exe
if errorlevel 1 goto :fail
goto :done

:fixture
if not exist "%MHW_TEXT_BIN%" (
    echo MHW_TEXT_BIN does not point to a file. 1>&2
    goto :fail
)
cl %cc% /Febuild\standalone\test_awakening.exe ^
    tests\native_fixture.cpp tests\awakening_tests.cpp tests\planner_tests.cpp ^
    src\plan\planner.cpp src\rng\round.cpp tests\owned_resources.cpp %ld%
if errorlevel 1 goto :fail
build\standalone\test_awakening.exe
if errorlevel 1 goto :fail

:done
popd
exit /b 0

:fail
popd
exit /b 1

:usage
echo Usage: build_standalone.bat [--test] 1>&2
exit /b 2
