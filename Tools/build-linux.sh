#!/usr/bin/env bash
# Builds Multinome on Linux, including a Raspberry Pi (64-bit Raspberry Pi OS
# with the desktop). Run it from the Multinome folder:
#
#   ./Tools/build-linux.sh            install packages (asks for your password), build, run the tests
#   ./Tools/build-linux.sh install    the same, then add Multinome to the desktop menu
#
# The first build takes a while on a Pi (roughly 15-30 minutes on a Pi 4).
set -euo pipefail

cd "$(dirname "$0")/.."

echo "== Packages"
sudo apt-get update
sudo apt-get install -y build-essential cmake git pkg-config \
    libasound2-dev libfreetype-dev libfontconfig1-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
    libxrandr-dev libxrender-dev libxi-dev

echo "== JUCE"
git submodule update --init external/JUCE

echo "== Build"
jobs=$(nproc)
# A Pi with 4 GB or less can run out of memory with one job per core.
mem_gb=$(awk '/MemTotal/ { printf "%d", $2 / 1048576 }' /proc/meminfo)
if [ "$mem_gb" -le 4 ] && [ "$jobs" -gt 2 ]; then jobs=2; fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$jobs"

echo "== Tests"
build/mn_tests_artefacts/Release/mn_tests

app="$PWD/build/Multinome_artefacts/Release/Multinome"
echo
echo "Built: $app"

if [ "${1:-}" = "install" ]; then
    mkdir -p "$HOME/.local/bin" "$HOME/.local/share/applications" "$HOME/.local/share/icons"
    ln -sf "$app" "$HOME/.local/bin/multinome"
    cp Resources/icon.png "$HOME/.local/share/icons/multinome.png"
    cat > "$HOME/.local/share/applications/multinome.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Multinome
Comment=Step sequencer for monome grids
Exec=$app
Icon=$HOME/.local/share/icons/multinome.png
Categories=AudioVideo;Audio;Midi;
EOF
    echo "Added Multinome to the desktop menu (Sound & Video), and 'multinome' to ~/.local/bin."
fi

if ! pgrep -x serialoscd > /dev/null; then
    echo
    echo "Note: serialosc isn't running. Multinome needs it to see the grids:"
    echo "  https://monome.org/docs/serialosc/setup/"
fi
