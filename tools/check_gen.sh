#!/bin/sh
# Regenerates the hooked code for the check build and builds it. Only files that changed are rebuilt.
cd "$(dirname "$0")/.." || exit 1
python -I tools/recomp.py work/exe all work/gen_new > work/check_gen.log || exit 1
mkdir -p gen_check; python -I tools/adapters.py work/gen_new work/gen_new || exit 1
for f in work/gen_new/*; do cmp -s "$f" "gen_check/$(basename "$f")" || cp "$f" gen_check/; done
[ -f build32/build.ninja ] || cmake -G Ninja -B build32 -DCHECK32=ON -DCMAKE_C_COMPILER=clang > /dev/null
ninja -C build32 mt_check 2>&1 | grep -E 'error|warning|FAILED|Linking C exe|no work'
python -I tools/check_void.py || echo "error: a result is lost, see above"
