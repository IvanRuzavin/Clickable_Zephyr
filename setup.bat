@echo off
rem Windows entry point. Double-click it, or run: setup.bat [--yes] [--skip-sdk] ...
setlocal
cd /d "%~dp0"
where py >nul 2>nul && (set "PY=py -3") || (where python >nul 2>nul && (set "PY=python"))
if not defined PY (
    echo Python not found - installing Python 3.12 with winget...
    winget install --id Python.Python.3.12 -e --accept-source-agreements --accept-package-agreements || goto :fail
    echo.
    echo Python installed. Close this window, open a NEW terminal and run setup.bat again.
    pause
    exit /b 0
)
%PY% scripts\setup.py %*
if errorlevel 1 goto :fail
pause
exit /b 0
:fail
echo Setup failed. See the messages above.
pause
exit /b 1
