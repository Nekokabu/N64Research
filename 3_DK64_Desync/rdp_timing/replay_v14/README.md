# replay_v14 — 取り直したリストでの再生（v29 / v38 / v46）のハーネス出力

`vNN_v13h` = series v13、`vNN_v14` = series v14、`vNN_ya10` = v14 + `T_CLIPYA=10`（シザーの上にはみ出した行 10 clk、未採用の実験）、
`v46_cya` / `v46_cyb` = v14 + `T_CLIPYA=11` / `T_CLIPYB=11`（上 / 下にはみ出した行数を数えるための実行）。
比較: `python3 ../../tools/cmp.py ../../hw/v29_ntsc_001.txt full v29_v13h.txt v29_v14.txt`、`python3 ../v46/compare.py ../../hw/v46_ntsc_001.txt v46_v14.txt`。

作: Nekokabu <nekokabu@gmail.com>
