# ハーネスでの再生結果（series v21）

- `v57_v21.txt`: rdp_timing v57 を series v21 のハーネスで走らせた結果（`T_ZPASS=0.9`）。`../v57/compare.py ../../hw/v57_ntsc_001.txt v57_v21.txt`。series v20 は `../replay_v20/v57_v20.txt`。
- `task_timing_v21_modes_v21.txt`: task_timing v22 の試作版を series v21 のモデルで走らせた出力。`+replay` 系の行は遅延の較正前なので使わず、
  task_timing v21 と同じ行（idle / chase / +bigfifo / +bigfifo+frozen）だけを `../../tools/tt21cmp.py ../../hw/task_timing_v21_ntsc_001.txt ../replay_v19/task_timing_v21_v19.txt task_timing_v21_modes_v21.txt` で実機と比べます。
- `task_timing_v22_v21.txt`: task_timing v22（配布版）を series v21 のハーネスで走らせた結果（= `../task_timing_v22/ares_reference.txt`）。
- `dmamib_bar_v20.txt` / `dmamib_mgc_v20.txt` / `dmamib_dk64_v20.txt`: `ARES_DMA_MIB=1` の出力（BAR intro 2600 VI、MGC ログ a 2500 VI、DK64 6000 VI。series v20 のモデルで実行。場所の計数なのでモデルにほぼ依存しません）。
- ゲームのタスクログは `mgc_tasklog/ares_v21_*`、`dk64_tasklog/ares_v21*`、`bar_tasklog/ares_v21*`。再生リスト（VI オフ）は走らせ直していません。

作: Nekokabu <nekokabu@gmail.com>

追加（task_timing v22 の実機結果のあと）:
- `task_timing_v23_v21.txt`: task_timing v23（配布版）を series v21 のハーネスで走らせた結果（= `../task_timing_v23/ares_reference.txt`）。
- `task_timing_v23prelim_rsprun.txt`: v23 の試作版（ROM 自身の画面の位置が v22 と同じ版）を `T_RSPRUN=0.0092` 相当で走らせた出力。`+rsp_spin` などの条件がハーネスで 0.92% になることの確認用。
- `T_RSPRUN=0.0092` でのゲームのタスクログは同梱していません（結果は REPORT の「task_timing v22 の実機結果」の表）。
