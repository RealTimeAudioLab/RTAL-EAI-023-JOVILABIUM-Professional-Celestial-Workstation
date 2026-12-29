@echo off
cd /d "%~dp0"
py -3 studio.py --preview
if errorlevel 1 pause
