@echo off
setlocal
if "%FIT3_TOOLKIT%"=="" set "FIT3_TOOLKIT=%USERPROFILE%\fit3-toolkit"
python -I "%~dp0physics_smoke.py"
if errorlevel 1 exit /b 1
if not exist "%FIT3_TOOLKIT%\src\f3x\build_f3x.py" (
  echo FIT3_TOOLKIT must point to a Fit3 Toolkit checkout.
  echo Example: set FIT3_TOOLKIT=C:\src\fit3-toolkit
  exit /b 1
)
pushd "%FIT3_TOOLKIT%"
python -I src\f3x\build_f3x.py "%~dp0stickman_hook.c" "%~dp0hookrun.f3x" --name "Hook Run" --icon-kind hub
if errorlevel 1 (
  popd
  exit /b 1
)
python -I src\f3x\build_f3x.py --check "%~dp0hookrun.f3x"
set RESULT=%ERRORLEVEL%
popd
exit /b %RESULT%
