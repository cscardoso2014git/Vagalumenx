#!/bin/sh
# Compila o Vagalume.nro sem instalar nada alem do Docker.
set -e
docker run --rm -v "$PWD":/project -w /project devkitpro/devkita64 sh -c \
  "dkp-pacman -Syu --noconfirm switch-dev switch-sdl2 switch-sdl2_ttf switch-pkg-config && make"
echo "Pronto: Vagalume.nro"
