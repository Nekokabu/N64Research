# task_timing v99

作成: Nekokabu <nekokabu@gmail.com>

## 目的
ビートルアドベンチャーレーシング (J) のイントロの場面 3 で、1 VI で終わる軽いフレームのリストを単独で測る。

このゲームのフレームは、グラフィックのタスクの DP 割り込みが次の垂直割り込みより前（開始から約 0.91 VI 以内）に来れば 1 VI、来なければ 2 VI になる。場面 3 の 1 VI のフレームは dp が 0.77〜0.92 VI で、境界のすぐ下にある。ゲーム内のログでは、モデルのこれらのフレームの dp が、場面の VI 64〜128 付近で 2〜4% 短く、256〜384 付近で 2〜4% 長い。この差で 1 VI と 2 VI が入れ替わる（1 VI のフレーム: 実機 95、モデル 88。無改造 ROM では場面 3 が実機 409、モデル 400 フレーム）。

これまで単独で測ったリストは 2 VI のフレームが中心で、1 VI のフレームは測っていない。

## 内容
リストは `bar_m2810`、`bar_m2830`（場面 3 の VI 69 / 99）、`bar_m2968`、`bar_m2990`（VI 261 / 294）。描画コマンドは 345 / 359 / 346 / 329 個。

| 行 | 内容 |
|---|---|
| `q_off`、`q_game` | 実タスク（ゲーム自身の 8 KiB FIFO）。VI オフ / ゲームの VI + AI |
| `_bigfifo` | 1 MiB の FIFO |
| `_frozen` | RSP 単独、続いて RDP 単独 |
| `q_off_p0000` … | RDP 単独、VI オフ。先頭から n 個の描画コマンドだけを残す（32 個刻み） |

146 回。起動時の命令のループの試験も残してある。

## モデルの予測（パッチ 0077、VI オフ、tick）
| | m2810 | m2830 | m2968 | m2990 |
|---|---|---|---|---|
| 実タスクの dp | 471149 | 553256 | 508998 | 501310 |
| RDP 単独 | 431516 | 523780 | 484818 | 478251 |
| RSP 単独 | 264214 | 286524 | 216868 | 206174 |

全行は `python3 tools/tt86tasks.py <結果> ares_reference.txt`、接頭辞の行は `python3 tools/tt97prefix.py <結果> ares_reference.txt`。

## 使い方
- ROM: `task_timing_v99.z64`（NTSC、8 MB 必須、約 17 MB）。結果: SD の `rdp_timing/task_timing_v99_NNN.txt`。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。

## 出典
- 自前の測定（task_timing v86、v97、v98、ゲーム内ロガー v7）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
