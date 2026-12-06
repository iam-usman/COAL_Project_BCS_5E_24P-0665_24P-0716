@echo off
rem Builds MARIO.COM (flat binary, .COM format, entry at offset 100h).
rem Needs nasm.exe on the PATH. Include files are found through -I src/
nasm -f bin -I src/ src\mario.asm -o MARIO.COM -l mario.lst
if errorlevel 1 (
    echo.
    echo BUILD FAILED - read the first error above, fix it, run build.bat again.
    exit /b 1
)
echo Built MARIO.COM
