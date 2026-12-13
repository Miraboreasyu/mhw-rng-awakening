@echo off
setlocal
set "SRC=%~1"
if not defined SRC set "SRC=%MHW_RNG_SDK_DIR%"
if not defined SRC set "SRC=%~dp0..\mhw_rng\include"
if not exist "%SRC%\mhw_rng_api.h" exit /b 1
if not exist "%~dp0include" mkdir "%~dp0include"
copy /y "%SRC%\mhw_rng_api.h" "%~dp0include\mhw_rng_api.h" >nul
exit /b %ERRORLEVEL%
