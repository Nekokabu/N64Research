#!/bin/bash
# evalall.sh TAG BIN [ENV...]: run the replay ROMs v29 / v38 / v46 / v51 and print the summary against the console
TAG=$1; B=$2; shift 2; R=/home/claude/out/rb_runs; H=/home/claude/out/final_v8/hw
cd $R
./runrom.sh $B /home/claude/out/rb_v29 rdp_timing_v29.z64 $R/v29_$TAG.txt "$@" >/dev/null &
./runrom.sh $B /home/claude/out/rb_v38 rdp_timing_v38.z64 $R/v38_$TAG.txt "$@" >/dev/null &
wait; true
./runrom.sh $B /home/claude/out/rb_v46 rdp_timing_v46.z64 $R/v46_$TAG.txt "$@" >/dev/null &
./runrom.sh $B /home/claude/out/rdp_timing_v51 rdp_timing_v51.z64 $R/v51_$TAG.txt "$@" >/dev/null &
wait; true
python3 $R/evalsum.py $TAG
