#!/bin/bash
# ROM の場所: MGC=/home/claude/mgc DK=/home/claude/dk64 BAR=/home/claude/bar（同梱していません。README.md 参照）
# usage: run_set.sh OUTDIR [ENV...] : the 4 MGC task logs + the DK64 / BAR task logs with the given knobs (restored 2026-11-11)
O=$1; shift
T=$(cd "$(dirname "$0")" && pwd)
K="$(cat $T/knobs_v6.txt) T_CPUX=9.95 T_CPUXI=6.1 T_CPUXW=5 T_CPUXU=2.6 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1"
H=${HEADLESS:-/home/claude/ares/build/headless/headless}
F=$(dirname $T)
mkdir -p $O
cd /home/claude/mgc
env $K "$@" ARES_FORCE_SRAM=96 $H mgc_tasklog.z64 9800 --dumpram $O/ram_main@9799 >/dev/null 2>&1 &
env $K "$@" ARES_FORCE_SRAM=96 $H mgc_tasklog_a.z64 3800 --dumpram $O/ram_a@3799 >/dev/null 2>&1 &
env $K "$@" ARES_FORCE_SRAM=96 $H mgc_tasklog_b.z64 7200 --dumpram $O/ram_b@7199 >/dev/null 2>&1 &
wait
env $K "$@" ARES_FORCE_SRAM=96 $H mgc_tasklog_c.z64 11400 --dumpram $O/ram_c@11399 >/dev/null 2>&1 &
(cd /home/claude/dk64 && env $K "$@" ARES_FORCE_SRAM=32 $H dk64_tasklog.z64 ${DKFRAMES:-14600} --dumpram $O/ram_dk@$((${DKFRAMES:-14600}-1)) >/dev/null 2>&1) &
(cd /home/claude/bar && env $K "$@" ARES_FORCE_SRAM=32 $H bar_tasklog.z64 ${BARFRAMES:-4000} --input $T/bar_input.txt --dumpram $O/ram_bar@$((${BARFRAMES:-4000}-1)) >/dev/null 2>&1) &
wait
cd $F/mgc_tasklog
for v in main a b c; do
  python3 -c "d=open('$O/ram_$v','rb').read(); open('$O/ares_$v.srm','wb').write(d[0x7E8000:0x7E8000+96*1024])"
  python3 decode_tasklog.py $O/ares_$v.srm > $O/ares_${v}_frames.txt
done
