# task_timing v92

作成: Nekokabu <nekokabu@gmail.com>

## 目的
実タスク（ゲーム自身の FIFO）の進み方を、リストの位置ごとに実機とモデルで比べる。

task_timing v91 で、RDP の横で再生した転送が RDP を遅らせる量は、VI が絵を読んでいるあいだ間隔の項をなくせばモデルと合った（リストごとに ±4%）。それでも、ゲームの VI のもとで実タスクの横の RDP は、実機のほうがモデルより 1000〜5000 tick 速い（v86、v90）。VI オフでは合う。再生では出ない差なので、実タスクの中のどこで差が付くかを見る。

## 内容
`bar_s1716`、`bar_h2414`、`bar_g2760`、`bar_g3395`、CPU の負荷なし。

| 行 | 内容 |
|---|---|
| `q_off` / `q_game` | 実タスク、CPU は Cause で待つだけ（v86 / v90 と同じ） |
| `_poll` | 実タスク、CPU のポーリングループが DPC_END と DPC_CURRENT を読む |
| `_bigfifo` / `_bigfifo_poll` | 1 MiB FIFO（RSP は待たない）、同じ 2 通り |
| `_frozen` | RDP 単独 |

10 行 × 4 リスト × 2 回 = 80 回。ポーリングの行の出力:
- U 行: 最初の DPC_END 書き込みまでの tick、RDP が渡された分をすべて読み終えて待っていた tick、DPC_END の書き込み回数、FIFO の折り返し回数
- TR 行（最後の回）: 15625 tick ごとの「RSP が渡したバイト数 / RDP が読んだバイト数」
- Q 行（最後の回、ゲームの FIFO）: どちらかが進むたびの「tick . 渡したバイト . 読んだバイト」
- E 行（最後の回、1 MiB FIFO）: RDP が RSP を待った区間

## モデルの予測（パッチ 0070）
`ares_reference.txt`。`tools/tt92progress.py` で、リストの 1/8 ごとに「RSP が渡した時刻」と「RDP が読んだ時刻」の実機とモデルの差が出る。

## 使い方
- ROM: `task_timing_v92.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v92_NNN.txt`。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0070 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v86、v90、v91）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
