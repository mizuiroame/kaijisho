#!/bin/sh
# Builds KaiJisho.nro with a devkit image (ounce-devkit, https://github.com/ouncebrew/ounce-devkit):
#   sh tools/build_nro.sh [make's arguments, as GPU=0]
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
export MSYS_NO_PATHCONV=1
exec docker run --rm --network none -m 2g --memory-swap 2g --cpus ${CPUS:-3} -v "$root:/src" -w /src ${DEVKIT:-ounce-devkit} \
  timeout 900 make -j3 "$@"
