#!/usr/bin/env bash
# Shim: all build logic lives in tools/build.ps1 (pwsh 7, cross-platform).
# pwsh is already a hard dependency of this project (CMake vendor resolution).
exec pwsh -NoProfile -File "$(dirname "$0")/build.ps1" "$@"
