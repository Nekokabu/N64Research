# task_timing v86

作成: Nekokabu <nekokabu@gmail.com>

## 目的
ビートルアドベンチャーレーシング (J) のイントロで、モデルのフレーム数が足りない場面（2〜4、6）の原因を、タスク単位で調べる。

ゲーム内ロガーの既存の実機データを場面ごとに見直すと、モデルは場面 2 と場面 3 で RSP の時間が 1.5〜1.9% 長く（場面 1 は 0.8% 短い）、場面 3 の最初の 138 フレームでは 1 VI で終わるフレームが実機 47 に対し 41 だった。RDP 単独の時間はどの場面のリストでも ±1% で合っているので、差は RSP の側（RSP 単独の時間、または RDP と並行して動くときの時間）にある。

## 内容
6 本のタスク（場面 1: `bar_s1716`、場面 2: `bar_h2172`・`bar_h2414`・`bar_h2695`、場面 3: `bar_g2760`、場面 4: `bar_g3395`）を、CPU の負荷なし（Cause レジスタで待つ）で 3 通りに実行する。

| 行 | 実行方法 | 見る値 |
|---|---|---|
| `q_off` / `q_game` | ゲームと同じ（8 KiB FIFO） | t_sp（RDP の横で、FIFO 待ちを含む RSP の時間）、t_dp |
| `_bigfifo` | 1 MiB FIFO（RSP は RDP を待たない。両方動く） | t_sp（RDP の横の RSP）、t_dp |
| `_frozen` | 1 MiB FIFO、RDP 凍結 | t_sp（RSP 単独）、t_dp（RDP 単独） |

`q_off` = VI オフ、`q_game` = ゲームの VI + AI。6 行 × 6 タスク × 2 回 = 72 回。

## モデルの予測（パッチ 0068、VI オフ、tick）

| タスク | RSP 単独 | RSP（1 MiB FIFO、RDP の横） | RSP（8 KiB FIFO） | RDP 単独 |
|---|---|---|---|---|
| bar_s1716 | 235922 | 235906 | 458276 | 473506 |
| bar_h2414 | 351732 | 351733 | 647172 | 750813 |
| bar_g2760 | 307603 | 307602 | 520752 | 515232 |
| bar_g3395 | 178593 | 178593 | 349772 | 464413 |

モデルでは、動いている RDP の横でも RSP の時間は変わらない。実機で `_bigfifo` の t_sp が `_frozen` より長ければ、その差がモデルにない。

## 使い方
- ROM: `task_timing_v86.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v86_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0068 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（ゲーム内ロガー bar_tasklog、task_timing v45、v81〜v85）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
