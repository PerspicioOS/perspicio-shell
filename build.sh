#!/bin/sh
# Só compila e testa, sem instalar nada: ./build.sh [--integration]
set -e
cd "$(dirname "$0")"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
if [ "${1:-}" = "--integration" ]; then
    # Abre a shell num KWin sem tela (precisa de kwin-wayland, python3-dbus e python3-gi)
    cmake --build build --target shelltool
    python3 -u tests/integration/run.py build
fi
