@echo off
setlocal
if not "%~2"=="" exit /b 2
if not "%~1"=="" if /i not "%~1"=="--test" exit /b 2
pushd "%~dp0"
call sync_sdk.bat
if errorlevel 1 goto :failure
if /i "%~1"=="--test" (
  call ..\..\tools\build.bat --mod mhw_rng_awakening --with-tests --run-tests
) else (
  call ..\..\tools\build.bat --mod mhw_rng_awakening
)
if errorlevel 1 goto :failure
popd
exit /b 0
:failure
popd
exit /b 1
