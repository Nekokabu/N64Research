# task_timing v75

作成: Nekokabu <nekokabu@gmail.com>

## 目的
task_timing v72〜v74 と同じ測定を、ドンキーコング 64 (J) のリストで行う。

パッチ 0059〜0061 の値は、すべてビートルアドベンチャーレーシングのリストで測ったもの。0061（三角形・矩形の横の充填の課金を下げる）で BAR は実機に近づいたが、DK64 はゲーム内の RDP の時間が実機より 1.6% 短くなった。DK64 のリストの横で CPU の充填が RDP をどれだけ遅らせるかを直接測る。

## 方法
- RDP 単独。待ちのループは Cause レジスタを見るだけで、バスに触るのは充填だけ。
- `_nodraw` の行は、RDP を動かす前にリストの三角形と矩形をすべて No_Op に書き換える。
- 充填はこの ROM 自身のメモリ 64 KiB（RDP も VI も使わないメガバイト）。`_d16` = 16 バイトずつ（同じ行）、`_d4112` = 4112 バイトずつ（毎回別の行）。
- 充填 1 回の損失 =（充填ありの t_dp − なしの t_dp）÷ L 行の 7 列目 × 4/3 クロック。

## 内容
v52 / v58 と同じ 4 本（`dk_f32`、`dk_f120`、`dk_f211`、`dk_f330`）。

| 行 | VI | リスト | 充填 |
|---|---|---|---|
| `q_off` / `_d16` / `_d4112` | なし | 元のまま | なし / 同じ行 / 別の行 |
| `q_off_nodraw` / `_d16` | なし | 描画なし | なし / 同じ行 |
| `q_game` / `_d16` / `_d4112` | ゲームの VI + AI | 元のまま | なし / 同じ行 / 別の行 |
| `q_game_nodraw` / `_d16` / `_d4112` | ゲームの VI + AI | 描画なし | なし / 同じ行 / 別の行 |

各 2 回、88 行。

## 使い方
- ROM: `task_timing_v75.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v75_NNN.txt`（小さい）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0061 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v52、v58、v72〜v74）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
