#!/usr/bin/env bash
set -euo pipefail

echo "=========================================="
echo "  Selene. — macOS AU & VST3 Builder"
echo "=========================================="
echo ""

if ! xcode-select -p >/dev/null 2>&1; then
    echo "Xcode Command Line Tools are not installed yet."
    echo "Run: xcode-select --install"
    exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake is not installed yet. Install via: brew install cmake"
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

echo "[1/3] Configuring project (downloads JUCE 8.0.12 automatically on first run)..."
cmake -B "$BUILD_DIR" -S "$SCRIPT_DIR" -DCMAKE_BUILD_TYPE=Release

echo ""
echo "[2/3] Building Selene. (AU + VST3 + Standalone)..."
CPU_COUNT="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
cmake --build "$BUILD_DIR" --config Release -j "$CPU_COUNT"

echo ""
echo "[3/3] Verifying Audio Unit installation..."
if command -v auval >/dev/null 2>&1; then
    auval -v aufx Seln EmpC || true
fi

echo ""
echo "Done! Restart or rescan your DAW to load Selene."
