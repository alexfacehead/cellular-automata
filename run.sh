#!/usr/bin/env bash
# Builds Cellular Automata if needed, then starts it.
#   ./run.sh
# The first run installs SFML 2 (the graphics library) if it is missing.
set -euo pipefail
cd "$(dirname "$0")"

OS="$(uname -s)"

if [ "$OS" = "Darwin" ]; then
    if ! xcode-select -p >/dev/null 2>&1; then
        echo "The Xcode command line tools are needed to build. Install them with:"
        echo "  xcode-select --install"
        exit 1
    fi
    if ! command -v brew >/dev/null 2>&1; then
        echo "Homebrew is needed to install SFML. Get it from https://brew.sh and run this again."
        exit 1
    fi
    if ! brew list sfml@2 >/dev/null 2>&1; then
        echo "Installing SFML 2 with Homebrew (first run only)..."
        brew install sfml@2
    fi

elif [ "$OS" = "Linux" ]; then
    if ! command -v g++ >/dev/null 2>&1 || ! command -v make >/dev/null 2>&1 \
        || [ ! -e /usr/include/SFML/Graphics.hpp ]; then
        echo "Installing the compiler and SFML (first run only)..."
        if command -v apt-get >/dev/null 2>&1; then
            sudo apt-get update -qq
            sudo apt-get install -y g++ make libsfml-dev
        elif command -v dnf >/dev/null 2>&1; then
            sudo dnf install -y gcc-c++ make SFML-devel
        elif command -v pacman >/dev/null 2>&1; then
            sudo pacman -S --needed --noconfirm gcc make sfml
        else
            echo "Could not find apt, dnf or pacman."
            echo "Install g++, make and SFML 2.x with your package manager, then run this again."
            exit 1
        fi
    fi
    if grep -q "define SFML_VERSION_MAJOR *3" /usr/include/SFML/Config.hpp 2>/dev/null; then
        echo "Your system has SFML 3; this program needs SFML 2.x (2.5 or newer)."
        exit 1
    fi

else
    echo "Unsupported system '$OS'. On Windows, use run.bat."
    exit 1
fi

# make only recompiles when a source file has changed.
make --no-print-directory
exec ./cellular_automata "$@"
