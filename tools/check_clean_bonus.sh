#!/bin/sh
# The build without translated code in a bonus game's runs, compared with the original: check_clean_bonus.sh tank|sub [runs]. See check_clean.sh.
cd "$(dirname "$0")/.." || exit 1
g=$1; shift; mkdir -p work/cb/$g
cat > work/cb/one_$g.sh <<'R'
g=$1; m=$2; n=$3; l=$(grep "^$n|" tools/${g}_runs.txt); f=$(echo "$l"|cut -d'|' -f2); x=$(echo "$l"|cut -d'|' -f3); p=$(echo "$l"|cut -d'|' -f4)
X=TANK/TANK.EXE; C=80068e00; [ $g = sub ] && X=SUB/SUB.EXE && C=80047038; o=work/cb/$g/$m/$n; r=work/cb/$g/check/$n; rm -rf $o; mkdir -p $o
CUE="${CUE:-disc/game.cue}"
python -I tools/test_cards.py $o >/dev/null 2>&1
if [ $m = clean ]; then set -- ${EXE:-build_clean/mt_clean.exe} -y $r/shown.txt; else set -- build32_$g/mt_check.exe -m check -k 1 -n $C -q $o/shown.txt; fi
E=$1; shift; timeout 400 $E "$CUE" $f -x $X "$@" -c $o/sums.txt -e 200 -o $o $x -p "$p" > $o/log.txt 2>&1 < /dev/null || echo "$m/$n: exit $?"
R
[ $# = 0 ] && set -- $(cut -d'|' -f1 tools/${g}_runs.txt)
for n in $*; do [ -f work/cb/$g/check/$n/shown.txt ] || echo check $n; done | xargs -r -P 7 -L 1 sh work/cb/one_$g.sh $g
for n in $*; do echo clean $n; done | xargs -P 7 -L 1 sh work/cb/one_$g.sh $g
grep -aE "crashed|no function|does not have|nobody has seen" work/cb/$g/clean/*/log.txt
for n in $*; do printf '%-9s' $n; python -I tools/check_sequence.py work/cb/$g/check/$n/sums.txt work/cb/$g/clean/$n/sums.txt | tail -n 1; done
