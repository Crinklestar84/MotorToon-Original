#!/bin/sh
# A bonus game's proof: check_bonus.sh tank|sub [runs]. Every run of tools/GAME_runs.txt (name|pictures|options|buttons) once comparing every call
# and once going on with the new results; pictures and memory must be equal.
cd "$(dirname "$0")/.." || exit 1
g=$1; shift; mkdir -p work/bn/$g
cat > work/bn/one_$g.sh <<'R'
g=$1; m=$2; n=$3; l=$(grep "^$n|" tools/${g}_runs.txt); f=$(echo "$l"|cut -d'|' -f2); x=$(echo "$l"|cut -d'|' -f3); p=$(echo "$l"|cut -d'|' -f4)
X=TANK/TANK.EXE; [ $g = sub ] && X=SUB/SUB.EXE; o=work/bn/$g/$m/$n; rm -rf $o; mkdir -p $o
CUE="${CUE:-disc/game.cue}"
python -I tools/test_cards.py $o >/dev/null 2>&1
LOOPS=$o/loops timeout 400 build32_$g/mt_check.exe "$CUE" $f -x $X -m $m -k ${K:-1} -e 200 -o $o $x -p "$p" > $o/log.txt 2>&1 < /dev/null || echo "$m/$n: exit $?"
R
[ $# = 0 ] && set -- $(cut -d'|' -f1 tools/${g}_runs.txt)
for n in $*; do echo check $n; echo swap $n; done | xargs -P 7 -L 1 sh work/bn/one_$g.sh $g
for m in check swap; do python -I tools/check_sum.py work/bn/$g/$m/*/log.txt > work/bn/$g.$m; tail -n 1 work/bn/$g.$m; done
grep -v "wrong    0" work/bn/$g.check work/bn/$g.swap | cut -c1-200 | head -20
python -I tools/check_same.py work/bn/$g/check work/bn/$g/swap $g
