# replay_v26 — series v26（パッチ 0031 / 0032）のハーネス出力

- `task_timing_v26_v26.txt`: task_timing v26 を series v26 で（`rdp_timing/task_timing_v26/compare.py hw/task_timing_v26_ntsc_001.txt これ`）。`_0031only.txt` は 0031 だけ（`T_AITASK=0 T_LOADVI=0` 相当）、`_v25.txt` は series v25。
- `games_v26.txt`: ゲーム 3 本（`tools/games.py`、`mgc_tasklog/parts.py`）。series v26 と、0031 だけの場合。
- `bar_seg0_v26.txt`: BAR intro の最初の場面の突き合わせ（`bar_tasklog/idle_cmp.py`、`seg0.py`）、垂直帰線の間の RDP の速さ（`tools/tt26_blank.py`）、ゲーム中の DPC カウンタ（`bar_tasklog/counters_cmp.py`）。

作: Nekokabu <nekokabu@gmail.com>
