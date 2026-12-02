#!/bin/sh
# Runs a command in the kaijisho-host image (no network), from Git Bash on the PC:
#   sh tools/run.sh python3 -I tools/build_db.py data/dl data/out
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
export MSYS_NO_PATHCONV=1
exec docker run --rm --network none -m ${MEM:-2g} --memory-swap ${MEM:-2g} --cpus ${CPUS:-3} \
  --security-opt seccomp=unconfined -v "$root:/src" -w /src -e PYTHONDONTWRITEBYTECODE=1 \
  kaijisho-host timeout "${LIMIT:-900}" "$@"
