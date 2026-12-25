#!/bin/bash
# Build one bench in WSL with pspdev: tools/build.sh transbench|icbench
#   from Git Bash: MSYS_NO_PATHCONV=1 wsl.exe -- bash /mnt/<drive>/<repo>/tools/build.sh icbench
# SMOKE=1: one round only, for the "does it start" run in an emulator. Output: <bench>/out/ (out_smoke/),
# or the folder in OUT_DIR.
set -e
export PSPDEV=${PSPDEV:-$HOME/pspdev}
export PATH=$PSPDEV/bin:$PATH
B=$1; ROOT=$(cd "$(dirname "$0")/.." && pwd); SRC=$ROOT/$B
NAME=$(sed -n 's/^TARGET = //p' "$SRC/Makefile")
OUT=$SRC/out; X=
if [ -n "$SMOKE" ]; then OUT=$SRC/out_smoke; X="-DROUNDS=1"; fi
OUT=${OUT_DIR:-$OUT}
[ -f "$SRC/ICON0.PNG" ] || python3 "$SRC/make_icons.py"
# compile on the Linux disk: hundreds of small files are several times slower on /mnt. Copied by content, so that a
# regenerated identical file is not rebuilt
W=${BUILD_DIR:-$HOME/.cache/ps2rcbench}
# Opening a file on /mnt is slow, so only files with a new size or time are compared.
# also the other benches whose objects this one links (../<bench>/ in its Makefile)
for d in $(printf '%s\n' common transbench "$B" $(grep -o '\.\./[a-z]*bench/' "$SRC/Makefile" | cut -d/ -f2) | sort -u); do
	mkdir -p "$W/$d"
	(cd "$ROOT/$d" && find . \( -path './out*' -o -path ./tools \) -prune -o -type f \( -name '*.[chS]' -o -name '*.inc' \
		-o -name '*.mk' -o -name Makefile -o -name '*.PNG' \) -printf '%s %T@ %p\n' | sort) > "$W/$d.new"
	touch "$W/$d.list"
	comm -13 "$W/$d.list" "$W/$d.new" | cut -d' ' -f3- | xargs -r -d '\n' -P 8 -n 16 bash -c '
		for f in "${@:3}"; do cmp -s "$1/$f" "$2/$f" || { mkdir -p "$(dirname "$2/$f")"; cp "$1/$f" "$2/$f" || exit 255; }; done' _ "$ROOT/$d" "$W/$d"
	mv "$W/$d.new" "$W/$d.list"
done
LOG=$SRC/build.log; : > "$LOG"
fail() { grep -n "error\|undefined\|multiple\|No rule" "$LOG" | head -20; exit 1; }
if [ "$B" != transbench ]; then
	OB=$(make -s -C "$W/$B" -f - print <<< $'include Makefile\nprint:\n\t@echo $(TB)')
	[ -z "$OB" ] || make -j8 -C "$W/transbench" $OB >> "$LOG" 2>&1 || fail
fi
cd "$W/$B"
rm -f main.o PARAM.SFO EBOOT.PBP
make -j8 EXTRA_CFLAGS="$X" >> "$LOG" 2>&1 || fail
grep -n "warning" "$LOG" | head || true
mkdir -p "$OUT"
cp EBOOT.PBP "$OUT"/
if [ -z "$SMOKE" ]; then
	cp $NAME.elf "$OUT"/
	psp-nm -n -S $NAME.elf > "$OUT"/$NAME.sym
	psp-objdump -d $NAME.elf > "$OUT"/$NAME.dis
fi
ls -l "$OUT"
