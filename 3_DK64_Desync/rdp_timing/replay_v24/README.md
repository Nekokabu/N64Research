# replay_v24 — series v24（パッチ 0001〜0029 + 9999）のハーネスの出力

series v24 は、series v23 にパッチ 0029（CPU のキャッシュ充填の損失を RDP の仕事ごとに）を足したものです（REPORT 追記 21）。
ハーネスのノブは `tools/knobs_v6.txt` + `T_CPUX=9.95 T_CPUXI=6.1 T_CPUXW=5 T_CPUXU=2.6 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1`（series v23 と同じ）。
0029 は既定で有効で、`T_CPUACT=0` で series v23 の動作（一定値 9.95 / 6.1）に戻ります。

- `v61_v24_zauto.txt`: rdp_timing v61（ゲームのリスト 29 本）。Z の通過率は自動（`T_ZPASS` なし）。REPORT 追記 21 の表の「series v24」。
- `v61_v23_zauto.txt`: 同じ ROM を series v23 で（同じ表の「series v23」）。
- `v61_v24_zpass09.txt`: 同じ ROM を `T_ZPASS=0.9` で。追記 20 の試行（作業ツリーのハーネスの `T_CPUACT=2`）と J 行 174 行が完全に一致することを確認した出力。
- `v68_v24_cpuact0.txt`: rdp_timing v68 を `T_CPUACT=0 T_ZPASS=0.9` で。series v23（`../replay_v23/v68_v23.txt`）と K 行 63 行が完全に一致。
- `v68_v24_cpuact0_xi0.txt`: 同じ設定で命令充填の損失を 0（`T_CPUXI=0`）にした出力。それでも ROM は命令充填 1 回あたり 0.2〜0.8 clk を報告する
  （DPC_CLOCK が、負荷のループがリストの終わりに気付くまで数え続けるため。REPORT 追記 21「DPC_CLOCK の読み方の補正」）。
- `v70_v24_zauto.txt`: rdp_timing v70（診断用）。= `../v70/ares_reference.txt`。
- `v71_v24_zauto.txt`、`v72_v24_zauto.txt`: rdp_timing v71 / v72（= 各 ROM の `ares_reference.txt`）。ares は Sync_Full の後ろの語を読み残さず、DPC_PIPEBUSY も数えない。
- `games_v24.txt`: `tools/run_set.sh` → `tools/games.py`、`mgc_tasklog/parts.py` の出力（DK64 / BAR / MGC）。追記 20 の試行と全指標が一致。
- ゲームのタスクログは `mgc_tasklog/ares_v24_*`、`dk64_tasklog/ares_v24*`、`bar_tasklog/ares_v24*`。
- 場面ごとの集計は `tools/v61_analysis/scenes.py`、DPC_PIPEBUSY による読み直しは `tools/v61_analysis/pipebusy.py`。
- 再生リスト（CPU 負荷なし）は 0029 の影響を受けないので走らせ直していません。task_timing の `chase` の行は影響を受けますが未再実行です。

作: Nekokabu <nekokabu@gmail.com>
