@echo off
cd /d "%~dp0"
py -3 -m venv .venv
if errorlevel 1 exit /b 1
.venv\Scripts\python.exe -m pip install -r requirements.txt pyinstaller
if errorlevel 1 exit /b 1
.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --windowed --onefile --collect-submodules serial --add-data "preview_state.txt;." --name RTAL_JOVILABIUM_STUDIO_V1_0_0_FINAL studio.py
if errorlevel 1 (pause & exit /b 1)
echo EXE: dist\RTAL_JOVILABIUM_STUDIO_V1_0_0_FINAL.exe
pause
