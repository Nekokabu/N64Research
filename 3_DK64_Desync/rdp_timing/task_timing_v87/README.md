# task_timing v87

作成: Nekokabu <nekokabu@gmail.com>

## 目的
三角形の時間を、高さ（ライン数）のクラスごとに測る。

task_timing v84 では、小さい三角形（8 ライン以下）だけを残したリストの時間がモデルで 3〜13% 長く（1 個あたり 12〜32 クロック）、大きい三角形は 0〜2% 短かった。task_timing v86 では、小さい三角形が中心のタスク（場面 1 の `bar_s1716`、場面 3 の `bar_g2760`）で RDP 単独の時間がモデルで 0.6〜0.9% 長く、ゲーム内でも場面 3 の RSP・RDP の時間が約 1% 長い。モデルのどの項（三角形 1 個あたりの固定分か、ラインあたりか）が長いのかを決める。

## 内容
RDP 単独（完成済みのリスト）、CPU の負荷なし、RSP 停止。リストは `bar_s1716`、`bar_h2414`、`bar_g2760`、`bar_g3395`（場面 1〜4）。矩形を外し、三角形を 1 クラスだけ残す。先頭の Z バッファの消去は残る（凍結中の RDP が取り込む 30 ワードに入っているため）ので、深度テストはゲームと同じ状態になる。

| 接尾辞 | 残す三角形 |
|---|---|
| `_nodraw` | なし |
| `_t2` / `_t4` / `_t8` | 2 ライン以下 / 3〜4 ライン / 5〜8 ライン |
| `_t16` / `_tbig` | 9〜16 ライン / 17 ライン以上 |

`q_off` = VI オフ、`q_game` = ゲームの VI + AI。12 行 × 4 リスト × 2 回 = 96 回。C 行（run 0）: クラスごとの三角形の数（5 個）とワード数（5 個）。クラスの時間 =（その行の t_dp − `_nodraw` の t_dp）÷ 三角形の数。

## モデルの予測（パッチ 0069、VI オフ、三角形 1 個あたりの tick）
`ares_reference.txt` から計算できる。例: bar_s1716 の `_t2` は 56 個で 5512 tick（1 個 98 tick）、`_t8` は 97 個で 28836 tick（1 個 297 tick）。

## 使い方
- ROM: `task_timing_v87.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v87_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0069 + ハーネス 9999、`ARES_PREFETCH=1` での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v84、v86、ゲーム内ロガー bar_tasklog v7）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
