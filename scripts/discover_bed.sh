#!/usr/bin/env bash
# discover_bed.sh — wrapper around scripts/discover_bed.py.
#
# Creates a local .venv if missing, installs bleak, and runs the scan.
# Safe to run repeatedly; fast after first use.

set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd -- "$HERE/.." && pwd)"
VENV="$REPO/.venv-discover"

if [ ! -d "$VENV" ]; then
    echo "[+] Creating $VENV"
    python3 -m venv "$VENV"
    "$VENV/bin/pip" install --quiet --upgrade pip
    "$VENV/bin/pip" install --quiet "bleak>=0.22"
fi

exec "$VENV/bin/python" "$HERE/discover_bed.py" "$@"
