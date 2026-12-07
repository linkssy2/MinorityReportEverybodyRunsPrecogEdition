#!/bin/sh
set -eu
command -v python3 >/dev/null 2>&1 || { printf '%s\n' 'Python 3 is required for this wrapper. You can also launch GameData/MinorityReport.exe through Steam.' >&2; exit 1; }
base=$(python3 -c 'from pathlib import Path; import sys; print(Path(sys.argv[1]).resolve().parent)' "$0")
exec python3 "$base/GameData/linux/launch.py" "$@"
