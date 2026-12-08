#!/usr/bin/env bash
# Cross-platform build (Linux/macOS). Windows uses build.ps1.
# Requires: cmake, a C++17 compiler (g++/clang++), vcpkg (auto-detected), pwsh (for vendor resolution).
set -euo pipefail
cd "$(dirname "$0")"

# Resolve Composer-style packages into vendor/ when manifest changed.
if [ ! -f vendor/packages.cmake ] || [ laravelcpp.json -nt vendor/packages.cmake ]; then
    if ! command -v pwsh >/dev/null 2>&1; then
        echo "ERROR: pwsh (PowerShell 7) required for package resolution. Install: https://aka.ms/powershell" >&2
        exit 1
    fi
    pwsh -NoProfile -File tools/vendor.ps1 || { echo "Package resolution failed." >&2; exit 1; }
fi

# Locate vcpkg toolchain: VCPKG_ROOT env, or ~/vcpkg default, or skip.
TOOLCHAIN=""
if [ -n "${VCPKG_ROOT:-}" ] && [ -f "$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" ]; then
    TOOLCHAIN="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
elif [ -f "$HOME/vcpkg/scripts/buildsystems/vcpkg.cmake" ]; then
    TOOLCHAIN="$HOME/vcpkg/scripts/buildsystems/vcpkg.cmake"
elif [ -f "/opt/vcpkg/scripts/buildsystems/vcpkg.cmake" ]; then
    TOOLCHAIN="/opt/vcpkg/scripts/buildsystems/vcpkg.cmake"
fi

if [ -z "$TOOLCHAIN" ]; then
    echo "WARNING: VCPKG_ROOT not set and vcpkg not found in ~/vcpkg or /opt/vcpkg." >&2
    echo "         Native deps (argon2) may fail to link." >&2
fi

BUILD_DIR="build"
CMAKE_ARGS=(-B "$BUILD_DIR" -S .)
if [ -n "$TOOLCHAIN" ]; then
    CMAKE_ARGS+=(-DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN")
fi

echo "Configuring (CMake + vcpkg manifest) ..."
cmake "${CMAKE_ARGS[@]}"

echo "Building laravelcpp ..."
cmake --build "$BUILD_DIR" --config Release

# Copy artefact to project root.
BUILT=""
for candidate in "$BUILD_DIR/Release/laravelcpp" "$BUILD_DIR/laravelcpp" "$BUILD_DIR/Release/laravelcpp.exe" "$BUILD_DIR/laravelcpp.exe"; do
    if [ -f "$candidate" ]; then BUILT="$candidate"; break; fi
done
if [ -z "$BUILT" ]; then echo "Build artefact not found in $BUILD_DIR." >&2; exit 1; fi
cp "$BUILT" laravelcpp
chmod +x laravelcpp

# Copy shared libs next to binary (Linux/macOS .so/.dylib).
for lib in "$BUILD_DIR"/vcpkg_installed/*/lib/libargon2.so* "$BUILD_DIR"/vcpkg_installed/*/lib/libargon2*.dylib*; do
    if [ -f "$lib" ]; then cp "$lib" . 2>/dev/null || true; fi
done

echo "Build complete."
echo "From this project directory, run: ./laravelcpp artisan serve"
