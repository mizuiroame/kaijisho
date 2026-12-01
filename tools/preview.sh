#!/bin/sh
# The preview (tests/preview) with a Japanese font of this Windows PC, which is only read:
#   sh tools/preview.sh
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
export MSYS_NO_PATHCONV=1
exec docker run --rm --network none -m ${MEM:-3g} --memory-swap ${MEM:-3g} --cpus 3 --security-opt seccomp=unconfined \
  -v "$root:/src" -v "C:/Windows/Fonts/BIZ-UDGothicR.ttc:/fonts/jp.ttc:ro" -e KAIDICTIONARY_CJK_FONT=/fonts/jp.ttc \
  -e PYTHONDONTWRITEBYTECODE=1 -e LANG_PREVIEW="${LANG_PREVIEW:-}" -w /src kaidictionary-host timeout 900 make -C tests/preview
