# task_timing v82

作成: Nekokabu <nekokabu@gmail.com>

## 目的
リストの終わり（Sync_Full から DP 割り込みまで）の時間がどこに属するかを測る。

task_timing v81（220 回完走）の結果:

- Set_Other_Modes、Set_Combine、Set_Tile、Set_Tile_Size、Set_Texture_Image は No_Op と同じ時間（モデルどおり）。
- 同期は 1 回 16〜22 tick（モデル 29）。
- **No_Op と Sync_Full だけのリストは、実機で「19553 + 2.004 × ワード数」tick（VI オフ、5 リストが ±13 tick で直線に乗る）、ゲームの VI では「22654 + 2.228 × ワード数」。モデルは「132 + 1.93 × ワード数」。**

v71 の実機の記録でも、DPC_CURRENT がリストの終わりに達してから DP 割り込みまで 17000〜24000 tick かかっている（モデルは即時）。つまり実機はどのリストでも終わりに約 19500 tick（RDP の約 26000 クロック、0.025 VI）を使い、モデルにはこの時間がない。一方、モデルは塗りつぶし矩形を長く見積もっている（v74: 1 リストの 10 個で実機 58800、モデル 81300 tick）ため、ビートルアドベンチャーレーシングのリストでは両者が相殺して全体の時間が合っていた。矩形の数や Sync_Full の数が違うゲームでは相殺しない。

## 内容
RDP 単独（完成済みのリスト）、CPU の負荷なし、RSP 停止。リストは `bar_s1716`、`bar_s1772`、`bar_g3395`。`q_off` = VI オフ、`q_game` = ゲームの VI + AI。

| 接尾辞 | 内容 |
|---|---|
| `_allnop` | No_Op と末尾の Sync_Full のみ（v81 と同じ） |
| `_sf0` / `_sf1` / `_sf16` / `_sf256` / `_sf2048` / `_sf6000` | 同じリストの、そのワード位置に 2 つ目の Sync_Full を置く。t_dp は 1 つ目の割り込みまで |
| なし / `_big` / `_small` / `_rect` / `_nodraw` | 元のリスト / 大きい三角形のみ / 小さい三角形のみ / 矩形のみ / 描画なし（v74 の行。今回は VI オフも） |

24 行 × 3 リスト × 2 回 = 144 回。S2 行: リスト、行、回、ワード位置、t_dp、2 つ目の割り込みの時刻（ポーリングで見た値）、DP 割り込みの数。

分かること:
- `_sf0` が 19500 tick 前後なら、この時間は Sync_Full そのものにある（前のワード数によらない）。小さければ、リストの長さか終端に関係する。
- 2 つ目の割り込みの時刻 − t_dp が「残りのワード数 × 2 + 19500」なら Sync_Full は後続のコマンドを止める。「残りのワード数 × 2」だけなら割り込みが遅れるだけで処理は進む。
- `_rect` − `_nodraw` で塗りつぶし矩形の時間（VI オフ）。

## モデルの予測（パッチ 0066、bar_s1716、VI オフ、tick）
`_allnop` 16018、`_sf0` 159、`_sf16` 304、`_sf256` 614、`_sf2048` 4074、`_sf6000` 11704。`_rect` 175718、`_nodraw` 105288。

## 使い方
- ROM: `task_timing_v82.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v82_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0066 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v71、v74、v80、v81）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
