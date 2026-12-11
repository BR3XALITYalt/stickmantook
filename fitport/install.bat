@echo off
setlocal
if "%FIT3_TOOLKIT%"=="" set "FIT3_TOOLKIT=%USERPROFILE%\fit3-toolkit"
if not exist "%FIT3_TOOLKIT%\src\device\f3x_install.py" (
  echo FIT3_TOOLKIT must point to a Fit3 Toolkit checkout.
  exit /b 1
)
if not exist "%~dp0hookrun.f3x" (
  echo Build fitport\hookrun.f3x first with fitport\build.bat.
  exit /b 1
)
pushd "%FIT3_TOOLKIT%"
python -I src\device\f3x_install.py install "%~dp0hookrun.f3x"
set RESULT=%ERRORLEVEL%
popd
exit /b %RESULT%
