#!/bin/sh
# Whole-game proof: compares every call, once going on with the old results and once with the new ones; pictures and memory must be equal.
cd "$(dirname "$0")/.." || exit 1
mkdir -p work; : > work/busy; trap "rm -f work/busy" EXIT
sh tools/check_run.sh check -k 1 -e 250 > work/chk/whole_check.txt; sh tools/check_run.sh swap -k 1 -e 250 > work/chk/whole_swap.txt
tail -n 1 work/chk/whole_check.txt; tail -n 1 work/chk/whole_swap.txt; grep -hE 'exit|DIFF|wrong +[1-9]' work/chk/whole_*.txt | head -20
grep -c "BAD ADDRESS" work/chk/check/*/log.txt work/chk/swap/*/log.txt | grep -v ":0$" | head -20      # game memory only for the chips: address_check in src/hw.c
python -I tools/check_same.py work/chk/check work/chk/swap
