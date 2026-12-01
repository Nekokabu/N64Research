# task_timing v81

作成: Nekokabu <nekokabu@gmail.com>

## 目的
v80 の再実行版。描画のないリストの時間がどこで使われるかを、同期コマンドを残したまま測る。

v80 は実機で 4 条件目（`q_off_nosync`）に停止した。描画ありのリストから Sync_Load / Sync_Pipe / Sync_Tile をすべて外すと、RDP はリストを最後まで取り込んだあと DP 割り込みを出さなかった（DPC_CURRENT = DPC_END、DPC_STATUS 060 = pipe busy + cmd busy のまま 6 秒）。同期なしのリストは実機では使えないので、v81 はどの行も同期を残す。

v80 で得られた値（bar_s1716、VI オフ、tick）:

| 行 | 実機 | モデル 0066 |
|---|---|---|
| 元のリスト | 470746 | 473503 |
| ロードなし | 387736 | 393069 |
| 描画なし | 125118 | 105228 |

ロード 122 回は描画の横で 83010 tick（モデル 80434、−3%）で、ロードの時間はほぼ合っている。描画なしでモデルに足りない約 20000 tick は、同期（307 回）かその他のコマンド（1509 ワード、うち Set_Other_Modes 778）にある。モデルはその他のコマンドを No_Op と同じ時間にしている。

## 内容
RDP 単独（完成済みのリスト）、CPU の負荷なし、RSP 停止。リストは v80 と同じ 5 本。`q_off` = VI オフ、`q_game` = ゲームの VI + AI。

| 接尾辞 | リストに残すもの |
|---|---|
| なし | すべて |
| `_nodraw` | 三角形・矩形以外 |
| `_noload` | ロード以外 |
| `_nodraw_noload` | 同期 + その他のコマンド |
| `_synconly` | 同期のみ |
| `_only2F` / `_only3C` / `_only35` / `_only32` / `_only3D` | 同期 + Set_Other_Modes / Set_Combine / Set_Tile / Set_Tile_Size / Set_Texture_Image のどれか 1 種類 |
| `_allnop` | No_Op と Sync_Full のみ |

22 行 × 5 リスト × 2 回 = 220 回。N 行（run 0）は v80 の 10 項目に続けて上の 5 種類のコマンド数。

## モデルの予測（パッチ 0066、bar_s1716、VI オフ、tick）
`_nodraw` 105291、`_nodraw_noload` 24878、`_synconly` と `_only*` はすべて 24880 前後（その他のコマンドは No_Op と同じ扱い）、`_allnop` 16048。実機で `_only*` が `_synconly` より長ければ、その種類のコマンドの時間が分かる。

## 使い方
- ROM: `task_timing_v81.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v81_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0066 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v72〜v80）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
