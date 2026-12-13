#!/usr/bin/env bash
#
# Build the standalone MT6589 LK project.
#
#   ./build.sh                 build lk, lk.bin and logo.bin
#   ./build.sh clean           remove previous objects first
#   ./build.sh -j8             parallel build
set -euo pipefail

TREE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT="${PROJECT:-asus}"
TOOLCHAIN_BIN="${TOOLCHAIN_BIN:-$HOME/toolchains/arm-linux-androideabi-4.9/bin}"
TOOLCHAIN_PREFIX="${TOOLCHAIN_PREFIX:-arm-linux-androideabi-}"
JOBS="${JOBS:-4}"
ARTIFACTS="${ARTIFACTS:-artifacts}"

CLEAN=0
for arg in "$@"; do
    case "$arg" in
        clean) CLEAN=1 ;;
        -j*)   JOBS="${arg#-j}" ;;
        *) echo "unknown argument: $arg" >&2; exit 2 ;;
    esac
done

[ -x "$TOOLCHAIN_BIN/${TOOLCHAIN_PREFIX}gcc" ] || {
    echo "toolchain not found: $TOOLCHAIN_BIN/${TOOLCHAIN_PREFIX}gcc" >&2
    echo "set TOOLCHAIN_BIN / TOOLCHAIN_PREFIX to a compatible EABI GCC" >&2
    exit 1
}

cd "$TREE_DIR"
export LC_ALL=C

if [ "$CLEAN" = 1 ]; then
    make clean TOOLCHAIN_PREFIX="$TOOLCHAIN_BIN/$TOOLCHAIN_PREFIX"
fi

echo "[build] project   : $PROJECT"
echo "[build] toolchain : $TOOLCHAIN_BIN/$TOOLCHAIN_PREFIX"
echo "[build] jobs      : $JOBS"

make -j"$JOBS" TOOLCHAIN_PREFIX="$TOOLCHAIN_BIN/$TOOLCHAIN_PREFIX"

OUT="$TREE_DIR/build/build-${PROJECT}"
mkdir -p "$TREE_DIR/$ARTIFACTS"
cp -f "$OUT/lk"                  "$TREE_DIR/$ARTIFACTS/"
cp -f "$OUT/lk.bin"              "$TREE_DIR/$ARTIFACTS/"
cp -f "$OUT/lk-no-mtk-header.bin" "$TREE_DIR/$ARTIFACTS/"
cp -f "$OUT/logo.bin"            "$TREE_DIR/$ARTIFACTS/"
cp -f "$OUT/lk.sym"              "$TREE_DIR/$ARTIFACTS/"
cp -f "$OUT/lk.size"             "$TREE_DIR/$ARTIFACTS/"
cp -f "$OUT/lk.lst"              "$TREE_DIR/$ARTIFACTS/"

echo "[build] artifacts:"
ls -l "$TREE_DIR/$ARTIFACTS"
echo "BUILD_OK"
