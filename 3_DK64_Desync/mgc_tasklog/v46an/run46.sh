#!/bin/bash
# usage: run46.sh TAG [ENV...] -> v46 and v29 replays in the harness
T=$1; shift
K="$(cat /home/claude/out/v7/knobs_v6.txt) T_CPUX=10 T_CPUXI=8.5 T_CPUXW=1 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1"
D=/home/claude/out/mgc/v46an
(cd /home/claude/out/rdp_timing_v46 && env $K "$@" /home/claude/ares/build/headless/headless rdp_timing_v46.z64 90000 --quiet 2>&1 | grep "^X" > $D/a46_$T.txt) &
(cd /home/claude/out/rdp_timing_v29 && env $K "$@" /home/claude/ares/build/headless/headless rdp_timing_v29.z64 60000 --quiet 2>&1 | grep "^X" > $D/a29_$T.txt) &
wait
