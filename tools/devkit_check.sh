#!/bin/sh
# Compiles the core and SQLite for the console, as the app's Makefile will, with warnings as errors (no .nro yet):
#   sh tools/devkit_check.sh        from Git Bash, with the kaicards-devkit image
root=$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))
export MSYS_NO_PATHCONV=1
exec docker run --rm --network none -m 2g --memory-swap 2g --cpus 3 -v "$root:/src:ro" kaicards-devkit timeout 600 sh -ec '
. /opt/devkitpro/switch2vars.sh
mkdir /tmp/out && cd /tmp/out
FLAGS="-O2 -g -ffunction-sections -fstack-protector-strong -fwrapv -fPIE -D__SWITCH__ -I$DEVKITPRO/libounce/include \
 -I/opt/devkitpro/portlibs/switch/include -I/src/third_party/sqlite"
SQLITE="-DSQLITE_OS_OTHER=1 -DSQLITE_THREADSAFE=0 -DSQLITE_TEMP_STORE=3 -DSQLITE_OMIT_LOAD_EXTENSION \
 -DSQLITE_OMIT_WAL -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_ENABLE_FTS5"
for f in /src/source/*.c; do
  aarch64-none-elf-gcc $CFLAGS $FLAGS -std=gnu11 -Wall -Wextra -Wshadow -Werror -c "$f"
done
aarch64-none-elf-gcc $CFLAGS $FLAGS $SQLITE -c /src/third_party/sqlite/sqlite3.c
aarch64-none-elf-size -t *.o
'
