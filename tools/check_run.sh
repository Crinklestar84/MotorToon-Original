#!/bin/sh
# Runs the check build in attract mode, in a championship race, in a single race with rivals, through the menus (with saving and loading), three times through the menus around a race (retry, retire, replay, a lost championship), and alone on each of the ten tracks, then adds the results up.  check_run.sh [check|new|old] [extra options]
cd "$(dirname "$0")/.." || exit 1
export CUE="${CUE:-disc/game.cue}" M="${1:-check}"; shift; export X="$*"
rm -rf "work/chk/$M"
cat > work/chk_one.sh <<'R'
n=$1; o=work/chk/$M/$n; mkdir -p "$o"
P="7000:8:8,7340:40:6,7380:40:6,7420:40:6,7560:4000:6,7800:4000:6,8100:4000:6,8400:4000:6000"
if [ "$n" = attract ]; then set -- 6500
elif [ "$n" = cup ]; then set -- 11000 -p "7000:8:8,7560:4000:6,7800:4000:6,8100:4000:6,8400:4000:6000"
elif [ "$n" = single ]; then set -- 10500 -p "7000:8:8,7340:40:6,7480:40:6,7560:4000:6,7800:4000:6,8100:4000:6,8400:4000:6,8700:4000:6000"
elif [ -f "tools/$n.txt" ]; then case $n in menus) F=10560;; races) F=10800;; timed) F=11300;; lost) F=10200;; videos) F=13150;; goodies) F=11400;; sticks|negcon) F=11200;; code) F=9100;; win) F=19000;; ending) F=29500;; third) F=18000;; record) F=12000;; free) F=11500;; theater) F=11800; python -I tools/test_cards.py "$o";; esac; set -- $F -p "$(cat tools/$n.txt)" -w "+90:60:8008e634:0,+90:60:8008e635:0,+90:60:8008e636:0,+90:60:8008e637:0$([ $n = code ] && echo ,+90:60:800e45a0:e,+90:60:800e45a4:f3,+90:60:800e45a5:b1,+90:60:800e45a6:4b,+90:60:800e45a7:98,+90:60:800e45a8:10,+90:60:800e45a9:0,+90:60:800e45aa:f,+90:60:800e45ab:c0,+90:60:800e45ac:0,+90:60:800e45ad:a,+90:60:800e45ae:3b,+90:60:800e45af:0,+90:60:800e45b0:98,+90:60:800e45b1:5f)$([ -f tools/$n.pokes ] && echo ,$(cat tools/$n.pokes))"; case $n in sticks) set -- "$@" -j 53;; negcon) set -- "$@" -j 23;; code) set -- "$@" -j 41,23;; esac      # other controllers; the code: see pad_code.py. Buttons made with pads.py; the memory card slot, which the demo leaves wrong
else set -- 10000 -p "$P" -w "7300:1500:8008c7d0:$n"; fi
# Searching the list of videos takes the old version most of a picture's time and clean C none, so later pictures would begin a sixtieth of a second apart.
# With this delay they do not. The same goes for the loop that fills the sky with stars before a name is entered (stars_start), whose own work is 6866 cycles. Found by comparing the time of every call (LOOPS=, CALLS= in src/check.c)
export CHARGE=stars_start:6866,ending_find:19560,order_clear:440+n; case $n in videos) CHARGE=$CHARGE,video_list_read:192000;; theater) CHARGE=$CHARGE,video_list_read:387629;; esac
case $M in clean) E=build_clean/mt_clean.exe; set -- "$@" -y "work/chk/fast/$n/shown.txt";; fast) E=build32_fast/mt_check.exe; set -- "$@" -n 800aa170 -q "$o/shown.txt"; M=original;; *) E=build32/mt_check.exe; set -- "$@" -n 800aa170 -q "$o/shown.txt";; esac
timeout 400 $E "$CUE" "$@" -m "$M" -r "$(case $n in attract) echo 1;; cup) echo 11;; single) echo 12;; menus) echo 13;; races) echo 14;; timed) echo 15;; lost) echo 16;; videos) echo 17;; theater) echo 18;; goodies) echo 19;; sticks) echo 20;; negcon) echo 21;; code) echo 22;; win) echo 23;; ending) echo 23;; third) echo 24;; record) echo 25;; free) echo 26;; *) echo $((n + 1));; esac)" -c "$o/sums.txt" -o "$o" $X > "$o/log.txt" 2>&1 < /dev/null || echo "$o: exit $?"
R
echo ending win third videos record theater free sticks negcon timed races menus goodies lost attract cup single code 0 1 2 3 4 5 6 7 8 9 | tr ' ' '\n' | xargs -P 7 -I{} sh work/chk_one.sh {}
case $M in clean|fast) exit;; esac; python -I tools/check_sum.py work/chk/$M/*/log.txt
