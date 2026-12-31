#!/bin/sh
# Grand Prix R: the same proof as check_whole.sh, for its own program. Runs the demo, a time attack with a new record, the options with saving and loading,
# the theater and a free run, comparing every call; then once more going on with the new results: pictures and memory must be equal.
cd "$(dirname "$0")/.." || exit 1
export CUE="${CUE:-disc/game.cue}"
# MODES=clean compares the build without translated code (see check_clean.sh) instead; it needs the pictures of an earlier check
MODES="${MODES:-check swap}"; mkdir -p work/chkr; for m in $MODES; do rm -rf work/chkr/$m; done
cat > work/chkr_one.sh <<'R'
m=${1%:*}; n=${1#*:}; o=work/chkr/$m/$n; mkdir -p $o; w=
case $n in
attract) f=6000; k="60 100";;
record) f=9500; k="60 100 x w100 x w100 x w500 c4000/700 w1200 r r x w20 x w20 r x w20 u x s w100 s w100 x w300 d d x w200 t w100 d x w900 s w100 d d x w300 d d d x w200 x w200 l x w200 x w200 x w200"
    w="+900:1600:800d55df:4"; for x in ac:0 ad:f2 ae:2b af:0 b4:0 b5:e4 b6:57 b7:0 bc:a0 bd:eb be:82 bf:0; do w="$w,+940:1600:800d68$x"; done;;
options) f=5500; k="60 60 d d d x w60 d x w200 l x w300 x w200 d x w200 x w200 d x w60 d x w60 r r r x w60 d x w60 r x w100 u u u u x w60 d r x w40 x r x w100 d d r x w60 t w100 d x w100";;
theater) f=7000; k="60 60 d d x w300 d d d d x w100 r x w300 x w300 u u u u x w200 x w900 s w200 d d x w300 t w200 t w300";;
free) f=6500; k="60 100 d x w100 d x w100 x w500 c4000/600 s w100 d x w900 c4020/400 w500 s w100 d d x w300 x w100 d x w100 u x w300 d d x w200 t w100";;
esac
case $n in options|theater|record) python -I tools/test_cards.py $o;; esac
if [ $m = clean ]; then E="${EXE:-build_clean/mt_clean.exe}"; A="-y work/chkr/check/$n/shown.txt"; else E=build32_r/mt_check.exe; A="-m $m -k 1 -n 800a3530 -q $o/shown.txt"; fi
timeout 400 $E "$CUE" $f -x R.EXE $A -c $o/sums.txt -e 250 -o $o -w "$w" -p "$([ $n = attract ] || python tools/pads.py r $k 2>/dev/null)" > $o/log.txt 2>&1 < /dev/null || echo "$o: exit $?"
R
for m in $MODES; do for n in attract record options theater free; do echo $m:$n; done; done | xargs -P 6 -I{} sh work/chkr_one.sh {}
if [ "$MODES" = clean ]; then
    grep -aE "crashed|no function|does not have" work/chkr/clean/*/log.txt
    for n in attract record options theater free; do printf '%-9s' $n; python -I tools/check_sequence.py work/chkr/check/$n/sums.txt work/chkr/clean/$n/sums.txt | tail -n 1; done; exit
fi
for m in check swap; do python -I tools/check_sum.py work/chkr/$m/*/log.txt > work/chkr/$m.txt; tail -n 1 work/chkr/$m.txt; done
grep -hE 'wrong +[1-9]' work/chkr/*.txt | head -20 | cut -c1-200; grep -c "CRASH\|FATAL\|BAD ADDRESS" work/chkr/*/*/log.txt | grep -v ":0$"
python -I tools/check_same.py work/chkr/check work/chkr/swap r
