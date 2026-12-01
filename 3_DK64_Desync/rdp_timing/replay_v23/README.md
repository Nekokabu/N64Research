# ハーネスでの再生結果（series v23）

- `v59_v23.txt`: rdp_timing v59 を series v23 のハーネスで走らせた結果（`T_ZPASS=0.9`）。`../v59/compare.py ../../hw/v59_ntsc_001.txt v59_v23.txt` で実機と並べます（series v22 は `../replay_v22/v59_v22.txt`）。
- `v60_v23.txt`: rdp_timing v60 を series v23 のハーネスで走らせた結果（= `../v60/ares_reference.txt` の元）。
- `v61_v23.txt`: rdp_timing v61 を series v23 のハーネスで走らせた結果（= `../v61/ares_reference.txt`）。`../v61/list_stats.txt` はこの実行の `ARES_SYNC_LOG=1` の出力から取った、リストごとの中身です。
- `v60_share_trial.txt` / `v59_share_trial.txt`: v60 の結果から作った式（Z 比較つきスパンの幅で CPU 転送の基本値を変える）を入れたハーネスで v60 / v59 を走らせた結果（`T_CPUSHARE=1 T_CPUX=10.4 T_CPUXI=6.3`）。**不採用**です（REPORT「v60 の実機結果」）。
- `v62_v23.txt`: rdp_timing v62 を series v23 のハーネスで走らせた結果（= `../v62/ares_reference.txt`）。
- `v61_mode_trial.txt`: v61 の回帰（アルファ比較 ×0.70、ATOMIC_PRIM ×0.87、Z なしのブレンド ×0.85）を入れたハーネスで v61 を走らせた結果（`T_CPUMODE=1`）。**採用は保留**です（REPORT「v61 の実機結果」）。
- `v63_v23.txt`: rdp_timing v63 を series v23 のハーネスで走らせた結果（= `../v63/ares_reference.txt`）。
- `v64_v23.txt`: rdp_timing v64 を series v23 のハーネスで走らせた結果（= `../v64/ares_reference.txt`）。
- `v65_v23.txt`: rdp_timing v65 を series v23 のハーネスで走らせた結果（= `../v65/ares_reference.txt`）。
- `v66_v23.txt`: rdp_timing v66 を series v23 のハーネスで走らせた結果（= `../v66/ares_reference.txt`）。
- `v67_v23.txt`: rdp_timing v67 を series v23 のハーネスで走らせた結果（= `../v67/ares_reference.txt`）。
- `v68_v23.txt`: rdp_timing v68 を series v23 のハーネスで走らせた結果（= `../v68/ares_reference.txt`）。
- `v69_v23.txt`: rdp_timing v69 を series v23 のハーネスで走らせた結果（= `../v69/ares_reference.txt`）。
- `harness_worktree.diff`: 試行のノブと `ARES_FEAT_LOG=1`（リストごとの時間の内訳）を足す差分（9999 を当てた木に対する差分。ノブは既定オフ。series の 9999 には入っていません）。
  `T_CPUSHARE`（v60 の式、不採用）、`T_CPUMODE`（v61 の回帰、不採用）、`T_CPUACT=1`（ロード + 塗りつぶしの回帰値、不採用）、
  **`T_CPUACT=2`（仕事ごとの損失: v60〜v68 の実測の表。REPORT 追記 20。パッチ 0029（series v24）としてコアに入れた実装の元）**。
- `v70_v23.txt`: rdp_timing v70（診断用）を series v23 のハーネスで走らせた結果（`T_ZPASS=0.9`）。series v24 の出力は `../replay_v24/`。
- ゲームのタスクログは `mgc_tasklog/ares_v23_*`、`dk64_tasklog/ares_v23*`、`bar_tasklog/ares_v23*`。
- 再生リスト（CPU 負荷なし）、task_timing（CPU は待つだけ。`chase` の行を除く）は 0028 の影響をほぼ受けないので走らせ直していません。task_timing の `chase` の行は影響を受けますが未再実行です。

作: Nekokabu <nekokabu@gmail.com>
