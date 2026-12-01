# replay_v15 — 再生 ROM・合成 ROM のハーネス出力（series v15 の評価に使ったもの）

- `v29_* / v38_*`: `sv13h` = series v13、`sv14` = series v14、`m15` = series v15。`*.txt.cyc` は各回（3 回ずつ）の RDP clk で、
  `tools/evalsum.py` が ares 側を定常状態（3 回目）に直すのに使います（Z 通過率の推定が前のリストから持ち越すため）。
- `v46_m15` / `v51_m15`: かたまり再生。`v32_m15`: 三角形の高さ・頂点型。`v50_m15`: v50（推定の通過率のまま）、`v50f_z1` / `v50f_z0`: 通過率を 1 / 0 に固定
  （`T_ZPASS`）。比較は `python3 ../../tools/v50cmp.py ../../hw/v50_ntsc_001.txt v50f_z1.txt v50f_z0.txt`、重なりの補正は `tools/zmix2.py`。

作: Nekokabu <nekokabu@gmail.com>
