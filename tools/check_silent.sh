#!/bin/sh
# Looks for what the usual comparison cannot see: something the original writes, or a function it calls, that clean C forgot, while it changed nothing in the
# situations tried (weapon_end forgot to give the car back to the player). First the calls (check_calls.py), then every run of the four games with the
# bytes scrambled that the original overwrites with what they already are (build32_silent*, see src/check.c). After check_gen.sh, check_gen_r.sh and
# check_gen_bonus.sh.  check_silent.sh [main] [r] [tank] [sub]
cd "$(dirname "$0")/.." || exit 1
export CUE="${CUE:-disc/game.cue}" SDL_AUDIO_DRIVER=dummy
[ $# = 0 ] && set -- main r tank sub
mkdir -p work/silent
for g in "$@"; do
    python tools/check_calls.py $g > work/silent/calls_$g.txt; tail -n 1 work/silent/calls_$g.txt
    v=_$g; [ $g = main ] && v=
    [ -f build32_silent$v/build.ninja ] || cmake -G Ninja -B build32_silent$v -DCHECK32=ON -DCODE=gen_check$v -DSILENT=ON -DCMAKE_C_COMPILER=clang > /dev/null
    ninja -C build32_silent$v mt_check | grep -E "error|FAILED"
    # the runs as in check_run.sh, check_r.sh and check_bonus.sh
    case $g in
    main) sed -n "/^cat > work\/chk_one.sh/,/^R$/p" tools/check_run.sh | sed '1d;$d' | sed 's#build32/mt_check.exe#build32_silent/mt_check.exe#; s#o=work/chk/$M/$n#o=work/silent/main/$n#; s#timeout 400#timeout 1500#' > work/silent/one_main.sh
        N="ending win third videos record theater free sticks negcon timed races menus goodies lost attract cup single code 0 1 2 3 4 5 6 7 8 9"; export M=check X=;;
    r) sed -n "/^cat > work\/chkr_one.sh/,/^R$/p" tools/check_r.sh | sed '1d;$d' | sed 's#build32_r/#build32_silent_r/#; s#o=work/chkr/$m/$n#o=work/silent/r/$n#; s# -k 1 # #; s#timeout 400#timeout 1500#' > work/silent/one_r.sh
        N="check:attract check:record check:options check:theater check:free";;
    *) cat > work/silent/one_$g.sh <<R
l=\$(grep "^\$1|" tools/${g}_runs.txt); o=work/silent/$g/\$1; mkdir -p \$o; python -I tools/test_cards.py \$o > /dev/null 2>&1
LOOPS=\$o/loops timeout 1500 build32_silent_$g/mt_check.exe "\$CUE" \$(echo "\$l" | cut -d'|' -f2) -x $([ $g = tank ] && echo TANK/TANK.EXE || echo SUB/SUB.EXE) -m check -k 50 -o \$o \$(echo "\$l" | cut -d'|' -f3) -p "\$(echo "\$l" | cut -d'|' -f4)" > \$o/log.txt 2>&1 < /dev/null || echo "\$1: exit \$?"
R
        N=$(cut -d'|' -f1 tools/${g}_runs.txt);;
    esac
    rm -rf work/silent/$g; echo $N | tr ' ' '\n' | xargs -P ${JOBS:-6} -I{} sh work/silent/one_$g.sh {}
    grep -ahE "DIFF" work/silent/$g/*/log.txt | sed 's/^\[[0-9]*\] //' | awk '{k=$2; for(i=3;i<=NF;i++) if($i=="memory"||$i=="fast"||$i=="result"){k=k" "$i" "$(i+1); break} n[k]++; if(!(k in one)) one[k]=$0} END{for(k in n) print n[k], one[k]}' | sort -k3 > work/silent/diff_$g.txt
    grep -ahE "SILENT " work/silent/$g/*/log.txt | awk '{n[$3]=1; t+=$4; b+=$5} $6{m[$3]=1} END{c=0; for(k in m) c++; d=0; for(k in n) d++; printf "'$g': %d functions tried again with %d bytes scrambled in %d calls, %d of them wrong\n", d, b, t, c}'
done
