#!/bin/bash
# Builds the reference: the original ReactOS Calc under Wine, driven by fuzz.py.
#   sudo apt install wine wine64 wine64-tools libwine-dev python3
#   tools/build-oracle.sh <reactos/base/applications/calc directory>
#   tools/fuzz.py 1000 42        # 1000 random sequences, seed 42
set -euo pipefail
SRC=$(realpath "$1"); HERE=$(cd "$(dirname "$0")" && pwd); OUT=$HERE/oracle-build
I=/usr/include/wine/wine
rm -rf "$OUT"; cp -r "$SRC" "$OUT"; cd "$OUT"; mkdir -p compat
cp "$HERE/wine-strsafe.h" compat/strsafe.h
sed -i '/reactos\/manifest_exe/d' resource.rc
sed -i -E 's/\b(asinh|acosh|atanh)\(/calc_\1(/g' fun_ieee.c
sed 's/#include "winmain.c"/&\n#include "rpn_ieee.c"/' "$HERE/oracle.c" > oracle.c
wrc --nostdinc -I$I/windows -I$I/msvcrt -I. -DUNICODE -D_UNICODE -DLANGUAGE_EN_US -o calc.res resource.rc
winegcc -mno-cygwin -mwindows -municode -O2 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0600 -DDISABLE_HTMLHELP_SUPPORT \
    -Icompat -I. -o oracle oracle.c fun_ieee.c utl_ieee.c htmlhelp.c theme.c calc.res \
    -ladvapi32 -lcomctl32 -luser32 -lshell32 -lgdi32 -lkernel32
# A separate Wine prefix without graphics: many times faster and leaves your ~/.wine alone
W=(env -i HOME="$HOME" PATH=/usr/bin:/bin WINEPREFIX="$OUT/prefix" WINEDEBUG=-all LC_ALL=C.UTF-8)
"${W[@]}" wine reg add 'HKCU\Software\Wine\Drivers' /v Graphics /t REG_SZ /d null /f
"${W[@]}" wineserver -k || true
echo "Reference ready: $OUT/oracle.exe"
