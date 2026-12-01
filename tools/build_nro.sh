#!/bin/sh
# Builds KaiDictionary.nro with the kaidictionary-devkit image: docker build -t kaidictionary-devkit - with FROM kaicards-devkit:
#   sh tools/build_nro.sh [make's arguments, as GPU=0]
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
export MSYS_NO_PATHCONV=1
exec docker run --rm --network none -m 2g --memory-swap 2g --cpus 3 -v "$root:/src" -w /src kaidictionary-devkit \
  timeout 900 make -j3 "$@"
