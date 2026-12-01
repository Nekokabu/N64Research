# task_timing v72

作成: Nekokabu <nekokabu@gmail.com>

## 目的
ロード・Sync・設定コマンドの横での CPU のデータ充填 1 回が RDP をどれだけ遅らせるかを、**充填の近くにレジスタの読みがない形**で測る。

v71 で、密なループ（DPC_CURRENT の読み + 充填）の値は「読みと充填の位置関係」で変わると分かった（読みの直後 0.9 クロック、それ以外 2.7〜4.2）。密なループではこの値を決められない。

## 方法
- RDP 単独。待ちのループは v35 と同じ（Cause レジスタで DP 割り込みを待つ。バスに触るのは充填だけ）。
- `_nodraw` の行は、RDP を動かす前にリストの三角形と矩形をすべて No_Op に書き換える。残るのはロード・Sync・設定コマンド。
- 充填 1 回の損失 =（負荷ありの t_dp − 負荷なしの t_dp）÷ RDP の部分の周回数（L 行の 7 列目）。

## 内容
ビートルアドベンチャーレーシング (J) の 3 本（`bar_g3395`、`bar_g2760`、`bar_f120`）。

| 行 | VI | リスト | 充填 |
|---|---|---|---|
| `q_off` / `q_off_d16` / `q_off_d4112` | なし | 元のまま | なし / 同じ行 / 毎回別の行 |
| `q_off_nodraw` / `_d16` / `_d4112` | なし | 描画なし | なし / 同じ行 / 別の行 |
| `q_off_nodraw_d16_j64` / `_d4112_j64` | なし | 描画なし | 充填の前に 0〜63 周の空き |
| `q_game` | ゲームの VI + AI | 元のまま | なし |
| `q_game_nodraw` / `_d16` / `_d4112` | ゲームの VI + AI | 描画なし | なし / 同じ行 / 別の行 |

充填はメガバイト 4 の下半分。各 2 回、72 行。

## 使い方
- ROM: `task_timing_v72.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v72_NNN.txt`（小さい。P 行なし）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0058 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v35、v59〜v71）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
