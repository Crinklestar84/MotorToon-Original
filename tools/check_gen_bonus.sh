#!/bin/sh
# The same as check_gen.sh for a bonus game: check_gen_bonus.sh tank|sub -> gen_check_tank, build32_tank/mt_check.exe
cd "$(dirname "$0")/.." || exit 1
g=$1; export LISTS="$PWD/game/bonus/$g"
rm -f work/gen_new_$g/clean_*; python -I tools/recomp.py work/exe all work/gen_new_$g > work/check_gen_$g.log || exit 1
mkdir -p gen_check_$g; python tools/adapters.py work/gen_new_$g work/gen_new_$g || exit 1
for f in gen_check_$g/clean_*; do [ -f "work/gen_new_$g/$(basename "$f")" ] || rm -f "$f"; done
for f in work/gen_new_$g/*; do cmp -s "$f" "gen_check_$g/$(basename "$f")" || cp "$f" gen_check_$g/; done
[ -f build32_$g/build.ninja ] || cmake -G Ninja -B build32_$g -DCHECK32=ON -DCODE=gen_check_$g -DCMAKE_C_COMPILER=clang > /dev/null
ninja -k 0 -C build32_$g mt_check 2>&1 | grep -E 'error|warning|FAILED|Linking C exe|no work'
