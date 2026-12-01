# BAR intro: series v22 のハーネスで項を 1 つずつ切った実行（2026-11-16）

`../seg0.py ../../hw/bar_tasklog_hw_005_normal_frames.txt <ファイル>` で、実機とフレーム番号で突き合わせます。
- `base`: series v22。`nocpu`: `T_CPUX=0 T_CPUXI=0 T_CPUXW=0 T_CPUXU=0`（CPU とのバス競合なし）。`nodma`: `T_DMAMODEL=0 T_DMAXB=0 T_DMAX=0`（SP DMA の損失なし）。
- `norsp`: `T_RSPRUN=0`（= series v21）。`noplace`: `T_PLACE=0 T_DMAPLACE=0`。`noai`: `T_AI=0`。
- `cpui74`: `T_CPUXI=7.4`（CPU の命令キャッシュ充填の損失を BAR のリストの実測値に。seg0 236 / seg1 313 フレーム）。

作: Nekokabu <nekokabu@gmail.com>
