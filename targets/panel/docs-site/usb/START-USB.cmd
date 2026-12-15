@echo off
setlocal
cd /d "%~dp0"
if exist ".installer-env\Scripts\python.exe" goto dependencies
where py >nul 2>&1
if errorlevel 1 goto python_on_path
py -3.12 -c "import struct,sys; assert sys.version_info[:2] == (3,12) and struct.calcsize('P') == 8"
if errorlevel 1 goto python_on_path
py -3.12 -m venv .installer-env
if errorlevel 1 goto failed
goto dependencies
:python_on_path
python -c "import struct,sys; assert sys.version_info[:2] == (3,12) and struct.calcsize('P') == 8"
if errorlevel 1 goto failed
python -m venv .installer-env
if errorlevel 1 goto failed
:dependencies
".installer-env\Scripts\python.exe" -m pip install --disable-pip-version-check --no-index --find-links wheels -r requirements-stock.txt
if errorlevel 1 goto failed
".installer-env\Scripts\python.exe" serve-stock.py
if errorlevel 1 goto failed
exit /b 0
:failed
echo Install 64-bit Python 3.12, extract the entire ZIP, then run START-USB.cmd again.
pause
exit /b 1
