#!/bin/sh
# Ubuntu/Linux version of build.bat: builds MARIO.COM with NASM.
nasm -f bin -I src/ src/mario.asm -o MARIO.COM -l mario.lst || { echo "BUILD FAILED - read the first error above"; exit 1; }
echo "Built MARIO.COM"
