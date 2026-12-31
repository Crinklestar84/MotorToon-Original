#!/bin/sh
# The build without translated code in all 28 runs of the main game, compared with the original (check_run.sh fast): the same
# pictures in the same order? Its work takes no time, so the original gets a processor that is 16 times as fast here (build32_fast). Loading takes
# less time too, so it waits for the moments the original showed its pictures (-y).
cd "$(dirname "$0")/.." || exit 1
[ -f build32_fast/build.ninja ] || cmake -G Ninja -B build32_fast -DCHECK32=ON -DCODE=gen_check -DFAST=ON -DCMAKE_C_COMPILER=clang > /dev/null
ninja -C build32_fast mt_check | tail -n 1
grep -qs "^ffffffff" work/chk/fast/menus/shown.txt || sh tools/check_run.sh fast -e 250
sh tools/check_run.sh clean -e 250
grep -aE "crashed|no function|does not have" work/chk/clean/*/log.txt
for n in $(ls work/chk/clean); do printf '%-9s' $n; python -I tools/check_sequence.py work/chk/fast/$n/sums.txt work/chk/clean/$n/sums.txt | tail -n 1; done
