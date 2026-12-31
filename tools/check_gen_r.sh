#!/bin/sh
# The same as check_gen.sh for Grand Prix R (R.EXE): its own hooked code (gen_check_r) and check program (build32_r/mt_check.exe).
cd "$(dirname "$0")/.." || exit 1
export LISTS="$PWD/work/lists_r"
python tools/second.py "$LISTS" > work/lists_r.txt || exit 1
python -I tools/recomp.py work/exe all work/gen_new_r > work/check_gen_r.log || exit 1
mkdir -p gen_check_r; python tools/adapters.py work/gen_new_r work/gen_new_r || exit 1
for f in work/gen_new_r/*; do cmp -s "$f" "gen_check_r/$(basename "$f")" || cp "$f" gen_check_r/; done
[ -f build32_r/build.ninja ] || cmake -G Ninja -B build32_r -DCHECK32=ON -DCODE=gen_check_r -DCMAKE_C_COMPILER=clang > /dev/null
ninja -C build32_r mt_check 2>&1 | grep -E 'error|warning|FAILED|Linking C exe|no work'
