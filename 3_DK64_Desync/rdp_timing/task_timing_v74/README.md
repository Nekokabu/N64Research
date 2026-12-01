# task_timing v74

作成: Nekokabu <nekokabu@gmail.com>

## 目的
描画コマンドの種類ごとに、CPU のデータ充填 1 回が RDP をどれだけ遅らせるかを測る（v72 と同じ、レジスタ読みのないループ）。

v72 / v73 では、g3395・g2760・f120 の三角形・矩形の横でモデルの課金が 0.5〜0.8 クロック高く、v35 の重いフレーム（s1716 など）では逆に 0.6〜0.9 低かった。リストの中身（大きい三角形 / 小さい三角形 / 矩形）で損失が違い、モデルはその差が小さすぎると見ている。

## 方法
RDP を動かす前に、リストの描画コマンドの一部を No_Op に書き換え、1 種類だけ残す。

| 行 | 残すもの |
|---|---|
| `q_game` / `q_game_d16` | 全部（元のリスト） |
| `q_game_big` / `_d16` | 9 ライン以上の三角形だけ |
| `q_game_small` / `_d16` | 8 ライン以下の三角形だけ |
| `q_game_rect` / `_d16` | 矩形（画面クリア、テクスチャ矩形）だけ |
| `q_game_nodraw` / `_d16` | 描画なし |

- `_d16` = 1 周に 1 回のデータ充填（メガバイト 4 の下半分、16 バイトずつ）。全行ゲームの VI + AI。
- リスト: `bar_s1716`、`bar_s1727`（v35 の 2 本）、`bar_g3395`、`bar_f120`。各 2 回、80 行。
- その種類の横での損失 =（その行の増分 − `_nodraw` の増分）÷（周回数の差）。`tools/tt74kinds.py`。

## 使い方
- ROM: `task_timing_v74.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v74_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0060 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v35、v72、v73）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
