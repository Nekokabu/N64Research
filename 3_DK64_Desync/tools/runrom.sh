#!/bin/bash
# runrom.sh BIN ROMDIR ROM OUT [ENV...]: run a test ROM in the harness until it prints DONE
B=$1; D=$2; R=$3; O=$4; shift 4
K="$(cat $(dirname "$0")/knobs_v6.txt) T_CPUX=9.95 T_CPUXI=6.1 T_CPUXW=5 T_CPUXU=2.6 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1"
cd $D || exit 1
env $K "$@" ARES_SYNC_LOG=1 stdbuf -oL /home/claude/bin/$B $R 80000 > $O 2> $O.err &
P=$!
for i in $(seq 1 1500); do sleep 1; grep -q "^DONE" $O 2>/dev/null && break; kill -0 $P 2>/dev/null || break; done
kill $P 2>/dev/null; pkill -P $P 2>/dev/null; wait $P 2>/dev/null
grep "^SYNC" $O.err | sed -E "s/^SYNC ([0-9]+) .* cyc=([0-9]+) .*/\1 \2/" > $O.cyc; rm -f $O.err
echo "$O $(grep -c '^X' $O) $(grep -c '' $O.cyc)"
