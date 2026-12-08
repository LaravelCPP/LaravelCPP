#!/usr/bin/env bash
# Cross-platform serve helper (Linux/macOS). Windows uses serve.ps1.
set -euo pipefail
cd "$(dirname "$0")"

# Build then serve.
bash build.sh
echo "Starting dev server ..."
exec ./laravelcpp artisan serve "$@"
