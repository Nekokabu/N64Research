# task_timing v65

作成: Nekokabu <nekokabu@gmail.com>

## 目的
v64 の続き。CPU のデータキャッシュの充填が RDP から奪う時間の「充填する場所（メガバイト）による違い」を、**VI ありの状態**（ゲームが動いている時の状態）で、コマンド 1 つずつ測る。

v64（VI なし）では、Z バッファと同じメガバイトの充填がモデルより大きく（広いスパンの間で 13.8 クロック、モデル 9.5）、ロードや状態コマンドの間でも、RDP が使っているメガバイトの充填は 3〜6 クロックかかった（モデル 1 前後）。一方、以前の測定（task_timing v35、VI あり、リスト全体の時間のみ）ではモデルのほうが大きい。ゲームは VI ありで動くので、その条件で種類別に測って決める。

## 内容
v64 と同じ ROM（ビートルアドベンチャーレーシング (J) の 3 本、RDP 単独、DPC_CURRENT だけを読む密なループ、1 周に 1 回 16 バイトずつ順に読む充填）。

| 行 | VI | 充填の場所 |
|---|---|---|
| `off_tight` | なし（VI_CTRL = 0） | なし（この回の基準） |
| `off_tight_d16@4` | なし | メガバイト 4（この回の基準） |
| `game_tight` | あり | なし |
| `game_tight_d16@4` | あり | メガバイト 4（誰も使わない） |
| `game_tight_d16@0` | あり | メガバイト 0（ゲームのコード） |
| `game_tight_d16@1` | あり | メガバイト 1（カラーバッファ、VI が読むメガバイト） |
| `game_tight_d16@3` | あり | メガバイト 3（Z バッファ） |
| `game_tight_d16@5` | あり | メガバイト 5（コマンドリストと同じ） |

各 2 回。起動時のプローブは v64 と同じく `# v64:` の行に出る。

## 使い方
- ROM: `task_timing_v65.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v65_NNN.txt`（400 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0054 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v35 / v64）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
