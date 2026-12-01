# task_timing v90

作成: Nekokabu <nekokabu@gmail.com>

## 目的
RDP がリストを読む場所（RDRAM のどのメガバイトか）で時間が変わるかを測る。

task_timing v22 以降、RDP 単独で測ったリストはすべてメガバイト 5（拡張パック側）の 1 MiB FIFO に置いていた。ゲーム自身の FIFO はメガバイト 0（0x0FDF80、8 KiB）、フレームバッファは 0x1DA800 と 0x200000、深度バッファは 0x3DA800 にある。

- task_timing v86: 同じタスクの横で、実機の RDP はゲームの FIFO のほうが 1 MiB FIFO より 660〜3260 tick 速い（モデルは 300〜660 tick）。
- task_timing v89: メガバイト 5 のリストで RDP 単独が合うように補正した候補は、RDP 単独の 6 リストでは ±1% に入るが、ゲーム内の dp は全場面で 0.2〜0.9% 長くなり、BAR のフレーム数が 8 減る。

メガバイト 5 での測定がゲームの状態を代表しているかを確かめる。

## 内容
1. 配置試験（起動時、`# v90 place test` 6 行）: No_Op 1024 / 8240 ワード + Sync_Full のリストを 0x040000、0x100000、0x200000、0x300000、0x400000、0x500000 に置き、凍結を解いてから DP 割り込みまでの tick を 3 回ずつ測る。
2. ゲームのタスク（`bar_s1716`、`bar_h2414`、`bar_g2760`、`bar_g3395`）、CPU の負荷なし:

| 行 | 内容 |
|---|---|
| `q_off` / `q_game` | ゲーム自身の FIFO（メガバイト 0）での実タスク |
| `_bigfifo_m5` / `_bigfifo_m4` / `_bigfifo_fb` | 1 MiB FIFO（RSP は待たない）を 0x500000 / 0x400000 / ゲームの VI が表示している側のフレームバッファ（このタスクは描かない。メガバイト 1 または 2）に置く |
| `_frozen_m5` / `_frozen_m4` / `_frozen_fb` | 同じ場所で、RDP を凍結してリスト完成後に解除（RDP 単独） |

`_fb` は VI オフ（`q_off`）のみ。12 行 × 4 リスト × 2 回 = 96 回。F 行（run 0）: FIFO の開始・終了アドレスとリストの終わり。

## モデルの予測（パッチ 0069）
`ares_reference.txt`。モデルでは場所による差はない（例: bar_h2414 の `q_off_frozen_*` は 3 行とも t_dp 750782 tick、配置試験は 6 か所とも 8240 ワードで 15989 tick）。

## 使い方
- ROM: `task_timing_v90.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v90_NNN.txt`（小さい）。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0069 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v83、v86、v89）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
