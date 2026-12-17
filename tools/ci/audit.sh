#!/usr/bin/env sh
# CI only: the no-Nintendo-files audit (tools/check_base_release.py) on a job's build output; exit 1 fails the job.
# CI has no game data, so the play folder is empty: the by-path, by-format and inside-the-pack checks run (no data pack,
# no Nintendo file type, no ROM image may be in any output); the by-content comparison needs the original data and runs
# on Anthony's PC (make_release.ps1 -Base).      Usage: sh tools/ci/audit.sh FILE...
set -eu
play="${RUNNER_TEMP:-/tmp}/mvr_noplay"
mkdir -p "$play"
PY=$(command -v python3 || command -v python)
"$PY" -I tools/check_base_release.py --play "$play" "$@"
