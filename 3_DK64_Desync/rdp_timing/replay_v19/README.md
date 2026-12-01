# ハーネスでの再生結果（series v19）

`task_timing_v21_v18.txt` / `task_timing_v21_v19.txt`: task_timing v21 を series v18 / v19 のハーネスで走らせた結果（ROM が出す T / U / TR 行）。
`tools/tt21cmp.py ../../hw/task_timing_v21_ntsc_001.txt task_timing_v21_v18.txt task_timing_v21_v19.txt` で実機と並べます。
`v55_v19.txt`: rdp_timing v55 を series v19 のハーネスで走らせた結果（`T_ZPASS=0.9`）。v29 / v53 の値は series v18 と同じです。
MGC のタスクログは series v18 と 1 行も変わらないので `mgc_tasklog/ares_v18_*` をそのまま使います。

作: Nekokabu <nekokabu@gmail.com>
