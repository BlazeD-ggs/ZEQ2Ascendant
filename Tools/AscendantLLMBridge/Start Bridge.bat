@echo off
setlocal
cd /d "%~dp0"

if not exist config.json (
    copy /y config.example.json config.json >nul
    echo Se creo config.json con el modo de prueba local.
)

if not defined ASCENDANT_RCON_PASSWORD (
    set /p "ASCENDANT_RCON_PASSWORD=Escribe la clave RCON temporal del juego: "
)

if not defined ASCENDANT_RCON_PASSWORD (
    echo No se indico una clave RCON.
    pause
    exit /b 1
)

if defined ASCENDANT_PYTHON if exist "%ASCENDANT_PYTHON%" (
    echo Usando Python configurado en ASCENDANT_PYTHON:
    "%ASCENDANT_PYTHON%" --version
    "%ASCENDANT_PYTHON%" ascendant_llm_bridge.py --config config.json %*
    goto finished
)

if exist "C:\Program Files\Blender Foundation\Blender 4.2\4.2\python\bin\python.exe" (
    echo Usando Python incluido con Blender 4.2:
    "C:\Program Files\Blender Foundation\Blender 4.2\4.2\python\bin\python.exe" --version
    "C:\Program Files\Blender Foundation\Blender 4.2\4.2\python\bin\python.exe" ascendant_llm_bridge.py --config config.json %*
    goto finished
)

where py >nul 2>nul
if not errorlevel 1 (
    py -3 -c "import sys; raise SystemExit(0 if sys.version_info ^>= (3, 10) else 1)"
    if not errorlevel 1 (
        echo Usando Python Launcher:
        py -3 --version
        py -3 ascendant_llm_bridge.py --config config.json %*
        goto finished
    )
)

where python >nul 2>nul
if not errorlevel 1 (
    python -c "import sys; raise SystemExit(0 if sys.version_info ^>= (3, 10) else 1)"
    if not errorlevel 1 (
        echo Usando Python del sistema:
        python --version
        python ascendant_llm_bridge.py --config config.json %*
        goto finished
    )
)

echo No se encontro Python 3.10 o posterior ni el Python de Blender 4.2.
echo Puedes definir ASCENDANT_PYTHON con la ruta de python.exe.

:finished
pause
