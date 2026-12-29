@echo off
cd /d "%~dp0"
if "%~1"=="" (
  echo Usage: VALIDATE_CDC.bat --port COM9 [--mixer]
  exit /b 2
)
py -3 -m pip install -r requirements.txt
if errorlevel 1 exit /b 1
py -3 validate_cdc.py %*
exit /b %errorlevel%
