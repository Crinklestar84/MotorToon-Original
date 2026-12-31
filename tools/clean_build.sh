#!/bin/sh
# Builds the clean game without translated code: build_clean/mt_clean.exe
cd "$(dirname "$0")/.." || exit 1
python tools/clean.py work/clean_new || exit 1
(cd work/clean_new && find . -name '*.[ch]') | while read -r f; do mkdir -p "work/clean/$(dirname "$f")"; cmp -s "work/clean_new/$f" "work/clean/$f" || cp "work/clean_new/$f" "work/clean/$f"; done
[ -f build_clean/build.ninja ] || cmake -G Ninja -B build_clean -DCLEAN=ON -DCMAKE_C_COMPILER=clang > /dev/null
ninja -k 0 -C build_clean mt_clean 2>&1
