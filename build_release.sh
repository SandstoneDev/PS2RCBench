#!/bin/bash
# Packs the nine programs into one release archive, dist/PS2RCBench-<version>.zip:
#
#   PSP/GAME/PS2RCB_<BENCH>/EBOOT.PBP     nine folders
#   PS2RCBench/                           README, licences, notices, MD5SUMS.txt
#
# Unzip it to the root of the Memory Stick; the programs then appear in the XMB under Game.
#
#   ./build_release.sh 1.0            the release: packs <bench>/out/EBOOT.PBP, builds nothing
#   ./build_release.sh 1.0 --build    builds all nine from source into dist/build/, packs dist/PS2RCBench-<version>-src.zip
#
# A release ships only the programs whose logs are in results/. Their checksums are in results/MEASURED.md5, and a
# program with another checksum stops the script before anything is packed. A new build has to run on the console first;
# then its line in MEASURED.md5 is replaced together with the logs.
#
# --build does not give the measured files byte for byte: common/ grew from bench to bench (log, exit, ARK report, opening of
# the counters, start of the Media Engine). The archive is therefore named -src and is not a release.
#
# REPLAYBENCH is not in the archive: it never ran on a PSP and needs a trace that is not published.
#
# Runs in Linux or WSL. Needs zip, unzip and md5sum; --build needs pspdev too (see tools/build.sh), and the generated sources
# of TRANSBENCH and VUBENCH (see their READMEs).
set -euo pipefail

die() { echo "ERROR: $*" >&2; exit 1; }
[ $# -ge 1 ] && [ $# -le 2 ] || die "usage: ./build_release.sh <version> [--build]"
VERSION=$1; MODE=${2:-}
[[ $VERSION =~ ^[0-9A-Za-z][0-9A-Za-z._-]*$ ]] || die "bad version: $VERSION"
[ -z "$MODE" ] || [ "$MODE" = --build ] || die "unknown option: $MODE"
for t in zip unzip md5sum; do command -v $t >/dev/null || die "$t not found"; done

ROOT=$(cd "$(dirname "$0")" && pwd)
MEASURED=$ROOT/results/MEASURED.md5
OUT=$ROOT/dist/PS2RCBench-$VERSION.zip
BENCHES="transbench icbench vubench gmembench gsgebench sndbench meportbench pacebench discportbench"
DOCS="README.md README.ru.md LICENSE LICENSE-PS2RC NOTICE THIRD-PARTY-NOTICES.md
	licenses/PSPSDK.txt licenses/COPYING.NEWLIB licenses/LGPL-2.1.txt licenses/pthread-embedded-vita-MIT.txt"

SRC=$ROOT
if [ "$MODE" = --build ]; then
	SRC=$ROOT/dist/build
	OUT=${OUT%.zip}-src.zip
	rm -rf "$SRC"
	export BUILD_DIR=$(mktemp -d)                            # empty: the benches share the objects of common/
	trap 'rm -rf "$BUILD_DIR"' EXIT
	for b in $BENCHES; do
		echo "== building $b"
		OUT_DIR=$SRC/$b/out bash "$ROOT/tools/build.sh" $b >/dev/null || die "$b: build failed, see $b/build.log"
	done
fi

# all checks first, then the archive
bad=0
for b in $BENCHES; do
	f=$SRC/$b/out/EBOOT.PBP
	want=$(awk -v b=$b '$2 == b {print $1}' "$MEASURED")
	[ -n "$want" ] || die "$b: no line in results/MEASURED.md5"
	[ -f "$f" ] || die "$b: no EBOOT.PBP in ${f%/*}"
	have=$(md5sum < "$f" | cut -d' ' -f1)
	if [ "$have" = "$want" ]; then echo "ok   $b $have"; else echo "DIFF $b $have, measured $want"; bad=1; fi
done
if [ $bad = 1 ]; then
	[ "$MODE" = --build ] || die "not the programs that ran on the console; nothing packed"
	echo "NOTE: DIFF lines are new builds that never ran on the console; not a release"
fi
for d in $DOCS; do [ -s "$ROOT/$d" ] || die "$d is missing"; done

STAGE=$(mktemp -d)                                         # not under /mnt in WSL: slow
trap 'rm -rf "$STAGE" ${BUILD_DIR:+"$BUILD_DIR"}' EXIT
mkdir -p "$STAGE/PS2RCBench" "$ROOT/dist"
for b in $BENCHES; do
	d=$STAGE/PSP/GAME/PS2RCB_${b^^}
	mkdir -p "$d"
	cp "$SRC/$b/out/EBOOT.PBP" "$d/"
done
for d in $DOCS; do install -Dm644 "$ROOT/$d" "$STAGE/PS2RCBench/$d"; done
cd "$STAGE"
find PSP -type f | sort | xargs md5sum > PS2RCBench/MD5SUMS.txt
# one fixed time and a sorted list: the same input gives the same archive
find . -exec touch -d '2026-01-01 00:00:00 UTC' {} +
find PSP PS2RCBench -type f | sort | TZ=UTC zip -q -X -9 release.zip -@
unzip -tqq release.zip || die "the archive is damaged"
cp release.zip "$OUT"
cd "$ROOT/dist"
md5sum "$(basename "$OUT")"
unzip -l "$OUT"
