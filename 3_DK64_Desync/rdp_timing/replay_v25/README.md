# replay_v25 — series v25（パッチ 0001〜0030 + 9999）のハーネスの出力

series v25 は、series v24 にパッチ 0030（損失の表を DPC_PIPEBUSY で読み直し、Z なしのブレンドのスパンを実測値に）を足したものです（REPORT 追記 23）。
ハーネスのノブは series v24 と同じ（`tools/knobs_v6.txt` + `T_CPUX=9.95 T_CPUXI=6.1 T_CPUXW=5 T_CPUXU=2.6 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1`）。`T_CPUACT=0` で series v23 の動作になります。

- `v61_v25_zauto.txt`: rdp_timing v61（ゲームのリスト 29 本）、Z の通過率は自動。場面ごとの集計は `tools/v61_analysis/scenes.py`（series v23 / v24 の出力は `../replay_v24/`）。
- `games_v25.txt`: `tools/run_set.sh` → `tools/games.py`、`mgc_tasklog/parts.py` の出力（DK64 / BAR / MGC）。
- ゲームのタスクログは `mgc_tasklog/ares_v25_*`、`dk64_tasklog/ares_v25*`、`bar_tasklog/ares_v25*`。
- rdp_timing v72 / v73 の `ares_reference.txt` は series v24 の出力です（走らせ直していません）。
- 表の予測と実機の比較（78 本）は `tools/v61_analysis/activity4.py`（= パッチ 0030 の表）、`activity3.py`（Z なしのブレンドを直す前）、`activity5.py`（広いスパンにまばらの値を使った場合との比較）。

作: Nekokabu <nekokabu@gmail.com>
