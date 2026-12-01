#!/bin/bash
# lists.sh OUTDIR: 再生 ROM（rdp_timing v29 / v38 / v42 / v46 / v51）が使うゲームのリスト（filesystem/*.bin）をハーネスから取り直す。
# ARES_DUMP_LISTS=first:last:dir は Sync_Full の通し番号が first..last のリストを書き出す。3 本ともフレームの中身はフレーム番号で決まるので、
# series v14 のハーネスで元と同じ大きさのリストが同じ番号（BAR は入力スクリプトの分だけずれた番号）に出る。v29 の ares の値（series v13）が 1 clk も違わず再現する。
# ROM の場所は run_set.sh と同じ（同梱していません）。
O=$1; T=$(cd "$(dirname "$0")" && pwd)
K="$(cat $T/knobs_v6.txt) T_CPUX=9.95 T_CPUXI=6.1 T_CPUXW=5 T_CPUXU=2.6 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1"
H=${HEADLESS:-/home/claude/ares/build/headless/headless}
mkdir -p $O/tmp
dump(){ # dir rom frames index name [extra args]
  local d=$1 rom=$2 fr=$3 idx=$4 name=$5; shift 5
  (cd $d && env $K ARES_DUMP_LISTS=$idx:$idx:$O/tmp $H $rom $fr "$@" >/dev/null 2>&1)
  mv $O/tmp/list_$(printf %06d $idx).bin $O/$name.bin
}
# name                 Sync_Full index   list bytes
dump /home/claude/mgc mgc_2011.z64  1500  152 mgc_p1_0152   #  93568
dump /home/claude/mgc mgc_2011.z64  3600 1802 mgc_p2_1802   # 239152
dump /home/claude/mgc mgc_2011.z64  5000 2555 mgc_p3_2555   # 470688
dump /home/claude/mgc mgc_2011.z64  7400 3794 mgc_p4_3794   # 299872
dump /home/claude/mgc mgc_2011.z64  7900 4055 mgc_p4_4055   # 257632
dump /home/claude/mgc mgc_2011.z64  8300 4316 mgc_p4_4316   # 358912
dump /home/claude/mgc mgc_2011.z64  8600 4544 mgc_p4_4544   # 205472
dump /home/claude/mgc mgc_2011.z64  9000 4772 mgc_p4_4772   # 339872
dump /home/claude/mgc mgc_2011.z64  9500 5075 mgc_p5_5075   # 160152
dump /home/claude/mgc mgc_2011.z64  9900 5360 mgc_p5_5360   # 112040
dump /home/claude/mgc mgc_2011.z64 10300 5549 mgc_p5_5549   # 133960
dump /home/claude/mgc mgc_2011.z64 10700 5810 mgc_p6_5810   # 211152
dump /home/claude/bar bar_j.n64 2400 1727 bar_i2274 --input $T/bar_input.txt   #  64512（intro 22 フレーム目）
dump /home/claude/bar bar_j.n64 2400 1767 bar_i2314 --input $T/bar_input.txt   # 170608（intro 62 フレーム目）
dump /home/claude/bar bar_j.n64 2400 1772 bar_2316  --input $T/bar_input.txt   # 174952
dump /home/claude/dk64 dk64j.n64 14600 6372 dk64_d6373                          # 246984
# dk64_797（350424 B、タイトル前）は同じ大きさのリストが見つからず未復元
rmdir $O/tmp; ls -la $O
