# task_timing v69

作成: Nekokabu <nekokabu@gmail.com>

## 目的
ゲームの中と同じ条件、つまり **RSP のタスクが動いている間**に、CPU のキャッシュ充填が RDP と RSP をどれだけ遅らせるかを測る。

v59〜v66 の充填の測定はすべて RDP 単独（RSP は停止）だった。モデルは、RSP が動いている間の CPU の転送 1 回ごとに 0.6 クロックを足している（task_timing v30〜v35 のリスト全体の時間から）。また、モデルでは充填があると RSP のタスク自体が 2.4% 長くなる。無改造の BAR のイントロは、この 2 つの値に敏感（0.6 を 0 にすると場面 1・2・5 が 5 フレームずつ増える）なので、直接測る。

## 内容
ビートルアドベンチャーレーシング (J) の 3 本（`bar_g3395`、`bar_g2760`、`bar_f120`）。すべて VI あり、コマンド 1 つずつ。

| 行 | RSP | 1 周あたりの充填 |
|---|---|---|
| `off_tight` | 停止 | なし（VI なし。基準） |
| `game_tight` / `game_tight_task` | 停止 / タスク実行中 | なし |
| `game_tight_seq1` / `game_tight_task_seq1` | 停止 / 実行中 | データ 1 回、同じ行 |
| `game_tight_fill1` / `game_tight_task_fill1` | 停止 / 実行中 | データ 1 回、毎回別の行 |
| `game_tight_iseq1` / `game_tight_task_iseq1` | 停止 / 実行中 | 命令 1 回、同じ行 |

各 2 回。

## 使い方
- ROM: `task_timing_v69.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v69_NNN.txt`（400 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0057 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v30〜v35、v59〜v68）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
