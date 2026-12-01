# task_timing v71

作成: Nekokabu <nekokabu@gmail.com>

## 目的
1. **ループ 1 周の時間がどこで延びるか**: v70 で、密なループ（DPC_CURRENT の読み）の 1 周は充填の有無によらず実機がモデルより 0.65〜1.35 tick 長く、重いリストほど大きいと分かった。P 行に「読み出し位置が変わるまでの周回数」（3 つ目の欄）を足し、処理中のコマンドごとに 1 周の時間を出す。
2. **v60 の「ロード / 設定コマンドの横のデータ充填は損失 0」の原因**: v64〜v70 では歩き方・領域によらず 2.8〜3.0 クロックだった。v60 はループが短く、充填が DPC_CURRENT の読みの直後に来ていた。同じ短いループを再現し、読みと充填の間、または充填の後ろに nop 12 個を入れて比べる。

## 内容
ビートルアドベンチャーレーシング (J) の 3 本（`bar_g3395`、`bar_g2760`、`bar_f120`）。RDP 単独、コマンド 1 つずつ。

| 行 | VI | ループ | 充填 |
|---|---|---|---|
| `off_tight` | なし | v66〜v70 のループ | なし |
| `off_short` | なし | 短いループ（v60） | なし |
| `off_short_seq1` | なし | 短いループ | 行順のデータ 1 回、読みの直後（v60 と同じ） |
| `off_short_seq1_d12` | なし | 短いループ | 同、読みと充填の間に nop 12 個 |
| `off_short_seq1_a12` | なし | 短いループ | 同、充填の後ろに nop 12 個 |
| `off_tight_seq1` | なし | v66〜v70 のループ | 行順のデータ 1 回 |
| `game_tight` | ゲームの VI + AI | v66〜v70 のループ | なし |

各 2 回、42 行。P 行の各項目は `tick.語数.周回数`（16 進）。

## 使い方
- ROM: `task_timing_v71.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v71_NNN.txt`（400 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0058 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v59〜v70）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
