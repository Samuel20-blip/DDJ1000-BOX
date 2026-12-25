@echo off
chcp 65001 >nul
set "PYTHONUTF8=1"
set "PY=%~dp0outils\venv\Scripts\python.exe"
if "%~1"=="" goto aide
"%PY%" "%~dp0outils\essai_stems.py" %*
if exist "%~dp0Essai stems" start "" "%~dp0Essai stems"
goto fin
:aide
echo Glisse 3 ou 4 chansons directement sur ce fichier.
:fin
echo.
pause
