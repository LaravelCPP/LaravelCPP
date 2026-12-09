#!/usr/bin/env bash
# Shim: all serve logic lives in tools/serve.ps1 (pwsh 7, cross-platform).
exec pwsh -NoProfile -File "$(dirname "$0")/serve.ps1" "$@"
