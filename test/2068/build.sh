#!/bin/sh
# Build the 2068 test programs into TAPs in build/2068 (git-ignored).
# Needs zmakebas from the tspico-firmware-build repo and sjasmplus.
set -e
cd "$(dirname "$0")"
ZMAKEBAS=${ZMAKEBAS:-../../../tspico-firmware-build/tools/zmakebas/zmakebas}
OUT=../../build/2068
mkdir -p "$OUT"

bas() {   # bas name: BASIC from name.bas, options from its #! zmakebas line
    opts=$(sed -n '1s/^#! zmakebas //p' "$1.bas")
    sed '/^#!/d' "$1.bas" > "$OUT/$1.src"
    $ZMAKEBAS $opts -o "$OUT/$1.tap" "$OUT/$1.src"
    rm "$OUT/$1.src"
}

bas pvhello

bas df2hicol
sjasmplus --nologo --msg=war df2hicol.asm
mv df2hicol.bin "$OUT/"
python3 codetap.py "$OUT/df2hicol.tap" df2hicolc 49152 "$OUT/df2hicol.bin"

bas pvread

bas bars

bas pvcompat
sjasmplus --nologo --msg=war pvcompat.asm
mv pvcompat.bin "$OUT/"
python3 codetap.py "$OUT/pvcompat.tap" pvcompatc 49152 "$OUT/pvcompat.bin"

bas hi8test
sjasmplus --nologo --msg=war hi8test.asm
mv hi8test.bin "$OUT/"
python3 codetap.py "$OUT/hi8test.tap" hi8testc 49152 "$OUT/hi8test.bin"

bas demo
sjasmplus --nologo --msg=war demo.asm
mv demo.bin "$OUT/"
python3 codetap.py "$OUT/demo.tap" democ 49152 "$OUT/demo.bin"
