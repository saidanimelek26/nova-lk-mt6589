#!/usr/bin/env bash
# Collect build and artifact evidence into docs/VERIFICATION.txt.
set -u
cd "$(dirname "$0")/.."

echo "== date =="; date -Is
echo "== host =="; uname -a; nproc; free -h | head -3; df -h . | tail -1
echo "== toolchain =="
TC="${TOOLCHAIN_BIN:-$HOME/toolchains/arm-linux-androideabi-4.9/bin}"
"$TC/arm-linux-androideabi-gcc" --version | head -1
"$TC/arm-linux-androideabi-ld.bfd" --version | head -1
python3 --version
echo "== build status =="
LOG=docs/build-legacy-final.log
echo -n "BUILD_OK lines: "; grep -c BUILD_OK "$LOG" || true
echo -n "fatal error lines: "; grep -c "fatal error:" "$LOG" || true
echo -n "make failure lines: "; grep -c "make: \*\*\*" "$LOG" || true
echo "== artifacts =="
ls -l artifacts
sha256sum artifacts/*
echo "== image verify (legacy) =="
python3 tools/verify-image.py
echo "== image verify (modern) =="
python3 tools/verify-image.py artifacts-modern
echo "== modern lk.bin hash =="
sha256sum artifacts-modern/lk.bin
echo "== elf header =="
"$TC/arm-linux-androideabi-readelf" -h artifacts/lk | grep -E "Class|Data|Type|Machine|Entry point|Flags"
echo "== symbols =="
"$TC/arm-linux-androideabi-nm" -C artifacts/lk | wc -l
echo "== critical symbols =="
grep -E " (lcm_driver_list|lcm_count|mtk_wdt_init|mt_disp_init|platform_init|mtk_detect_key)$" artifacts/lk.sym
echo "== symlinks in source tree =="
find . -type l -not -path './build/*' | wc -l
echo "== remaining external-path mentions (comments excluded by inspection) =="
grep -rnE "\.\./\.\./\.\./mediatek|mediatek/build|MTK_ROOT|mediatek/preloader|out/lk" \
    --include='*.mk' --include=makefile --include='*.c' --include='*.h' --include='*.sh' . \
    | grep -v '^./build/' | grep -v '^./docs/build.log' || true
echo "== source counts =="
find . -path ./build -prune -o -path ./artifacts -prune -o -type f -name '*.c' -print | wc -l
find . -path ./build -prune -o -path ./artifacts -prune -o -type f -name '*.h' -print | wc -l
echo "== tree size =="
du -sh .
