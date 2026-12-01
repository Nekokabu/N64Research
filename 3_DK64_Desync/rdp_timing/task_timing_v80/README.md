# task_timing v80

作成: Nekokabu <nekokabu@gmail.com>

## 目的
描画のないリストの時間がどこで使われるかを測る。

task_timing v78・v79 で、リストの三角形と矩形をすべて No_Op に置き換えた行（`_nodraw`）は、実機がモデルより 16〜20% 長かった（bar_s1716、ゲームの VI: 実機 142746、モデル 119258 tick）。差は軽いリストでも重いリストでも 20000〜25000 tick でほぼ一定。モデルではこの時間の 4 分の 3 がテクスチャのロード（1 リストに 120〜130 回）なので、ロードの時間が実機より短い可能性がある。ロードは軽いフレームの時間の約 17% を占めるため、フレーム全体では描画側の誤差と相殺していることになり、場面ごとのフレーム数の差の原因になりうる。

## 内容
RDP 単独（完成済みのリスト）、CPU の負荷なし、RSP 停止。リストは `bar_s1716`、`bar_s1727`、`bar_s1772`（場面 1）、`bar_h2414`（場面 2）、`bar_g3395`（場面 4）。

| 接尾辞 | No_Op に置き換えるコマンド |
|---|---|
| なし | なし（元のリスト） |
| `_nodraw` | 三角形、矩形 |
| `_noload` | Load_Tlut / Load_Block / Load_Tile |
| `_nosync` | Sync_Load / Sync_Pipe / Sync_Tile |
| `_nodraw_noload`、`_nodraw_nosync`、`_nodraw_noload_nosync` | 上の組み合わせ |
| `_allnop` | Sync_Full 以外すべて（No_Op 1 ワードの時間） |

`q_off` = VI オフ、`q_game` = ゲームの VI + AI。16 行 × 5 リスト × 2 回 = 160 回。N 行（run 0）はフィルタ前のリストのワード数（大きい三角形、小さい三角形、テクスチャ矩形、塗りつぶし矩形、ロード、同期、その他、No_Op、Sync_Full）と置き換えたワード数。

## モデルの予測（パッチ 0066、bar_s1716、tick）

| 項目 | VI オフ | ゲームの VI |
|---|---|---|
| 元のリスト | 473503 | 538741 |
| ロード 122 回 | 80434（1 回 659） | 94410（1 回 774） |
| 同期 307 回 | 8832（1 回 29） | 8829 |
| その他のコマンド 1509 ワード | 12（No_Op と同じ扱い） | 12 |
| No_Op 8240 ワード | 15962（1 ワード 1.9） | 15972 |

全リストの値は `ares_reference.txt` と、series の `rdp_timing/replay_v36/kinds_v80_model.txt`。

## 使い方
- ROM: `task_timing_v80.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v80_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0066 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v72〜v79）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
