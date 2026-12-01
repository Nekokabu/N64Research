# task_timing v91

作成: Nekokabu <nekokabu@gmail.com>

## 目的
SP DMA 転送 1 回が RDP をどれだけ遅らせるかを、転送の前の間隔ごとに、VI オフとゲームの VI で測る。

task_timing v90 で、リストを読む場所（メガバイト 5 / 4 / ゲームのフレームバッファ）による差はなかった（300 tick 以内。No_Op のリストは 6 か所とも同じ）。ゲーム内でのモデルの超過は RSP の横にある。ゲームの VI のもとで、実タスクの横の RDP は単独より実機で 31600〜42100 tick 長く、モデルでは 32300〜47800 tick（4〜13% 多い）。VI オフでは 1〜5% 多い。

実タスクでは RSP が FIFO の空きを待つため、転送は長い間隔のあとに来る。1 MiB FIFO では転送が続けて来る。間隔による差を直接測る。

## 内容
RDP 単独（完成済みのリスト、メガバイト 5）、CPU の負荷なし。その横で、マイクロコードがタスク自身の SP DMA 転送を表から再生する。表はモデル（パッチ 0069）で同じタスクを実行したログから作成（`filesystem/*.dmas`、bar_s1716 773 回、bar_h2414 967 回、bar_g2760 1050 回、bar_g3395 534 回）。

| 行の接尾辞 | 内容 |
|---|---|
| `_frozen` | 再生なし |
| `_r1` / `_r2` / `_r4` / `_r8` / `_r16` | 再生あり。転送の間隔を 1 / 2 / 4 / 8 / 16 倍（タスクの出力の書き込み先はメガバイト 5） |
| `_r1_m0` / `_r4_m0` | 出力の書き込み先をゲーム自身の FIFO（メガバイト 0、0x0FDF80）にしたもの |

`q_off` = VI オフ、`q_game` = ゲームの VI + AI。16 行 × 4 リスト × 2 回 = 128 回。R 行（毎回）: リスト、行、run、DP 割り込みまでに再生が始めた転送の数、t_dp、DP 割り込み時の SP_STATUS。1 回あたりの損失 =（t_dp − `_frozen` の t_dp）÷ 転送の数。

再生マイクロコード（`rsp_replay.S`）に転送のカウンタ（DMEM 0xFFC）を追加した。

## モデルの予測（パッチ 0069、転送 1 回あたりの RDP クロック）
VI オフ おおむね 36〜45、ゲームの VI 45〜54 で、間隔にも書き込み先にもほとんど依らない（`ares_reference.txt`、`tools/tt91replay.py`）。

## 使い方
- ROM: `task_timing_v91.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v91_NNN.txt`（小さい）。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0069 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v52、v79、v86、v90）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
