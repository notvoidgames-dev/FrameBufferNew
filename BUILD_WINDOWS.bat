@echo off
setlocal
cd /d "%~dp0"
where geode >nul 2>nul
if errorlevel 1 (
  echo ERROR: Geode CLI was not found in PATH.
  echo Install Geode CLI and the Geode SDK, then reopen this terminal.
  pause
  exit /b 1
)
if "%GEODE_SDK%"=="" (
  echo ERROR: GEODE_SDK is not set.
  echo Run: geode sdk install
  pause
  exit /b 1
)
echo Building FrameBuffer for Geometry Dash 2.2091...
geode build
if errorlevel 1 (
  echo.
  echo BUILD FAILED. Read the error output above.
  pause
  exit /b 1
)
echo.
echo Build finished. Look in the build folder for local.framebuffer.geode.
echo If a Geode CLI profile is configured, it may already be installed.
pause
