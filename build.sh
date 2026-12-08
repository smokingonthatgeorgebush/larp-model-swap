#!/usr/bin/env bash
# Needs the mingw-w64 cross compiler (Arch: pacman -S mingw-w64-gcc).
set -e
cd "$(dirname "$0")"
x86_64-w64-mingw32-gcc -shared -O2 -Wall -static -o swap.dll swap.c
echo "built swap.dll - copy it into the mods folder inside your Larp folder"
