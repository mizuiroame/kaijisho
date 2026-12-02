#!/bin/sh
# The preview (tests/preview) with the Japanese, Chinese and Korean fonts of this Windows PC, which are only read
# (on the console, the console's own are used):
#   sh tools/preview.sh                   every screen, in the nine languages
#   PREVIEW_ONLY=1 sh tools/preview.sh    only Settings, in English
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
export MSYS_NO_PATHCONV=1
exec docker run --rm --network none -m ${MEM:-3g} --memory-swap ${MEM:-3g} --cpus ${CPUS:-3} --security-opt seccomp=unconfined \
  -v "$root:/src" -v "C:/Windows/Fonts/BIZ-UDGothicR.ttc:/fonts/jp.ttc:ro" -v "C:/Windows/Fonts/msyh.ttc:/fonts/zh.ttc:ro" \
  -v "C:/Windows/Fonts/malgun.ttf:/fonts/ko.ttf:ro" -e KAIJISHO_CJK_FONT=/fonts/jp.ttc:/fonts/zh.ttc:/fonts/ko.ttf \
  -e PYTHONDONTWRITEBYTECODE=1 ${PREVIEW_ONLY:+-e PREVIEW_ONLY=1} ${PREVIEW_LANG:+-e PREVIEW_LANG=$PREVIEW_LANG} -w /src kaijisho-host timeout ${LIMIT:-2400} make -C tests/preview
