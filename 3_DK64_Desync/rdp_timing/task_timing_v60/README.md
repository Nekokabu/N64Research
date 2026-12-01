# task_timing v60

作成: Nekokabu <nekokabu@gmail.com>

## 目的
v59 の続き。CPU のデータキャッシュ充填が RDP から奪う時間を、**同じ行（2 KiB）の中の安い充填**についてコマンド 1 つずつ測る。

v59 の充填はすべて「別の行」の高い充填だった。結果は、三角形は大きさによらず 1 回あたり 9.1〜10.0 クロック、テクスチャのロード・Sync・状態コマンドは 2.3〜2.6 クロック（パッチ 0051）。ゲームの充填の多くは同じ行の中の安い充填なので、こちらもコマンドの種類で違うかを確認する。

## 内容
v59 と同じ ROM（ビートルアドベンチャーレーシング (J) の 3 本、RDP 単独、DPC_CURRENT だけを読む密なループ）。充填が 64 KiB をライン順にたどる行を追加した（128 回に 127 回が直前と同じ行）。

| 行 | VI | 1 周あたりの充填 | 充填の順 |
|---|---|---|---|
| `off_tight` | なし | 0 | - |
| `off_tight_seq1` | なし | 1 | ライン順（安い） |
| `off_tight_seq4` | なし | 4 | ライン順 |
| `off_tight_fill1` | なし | 1 | v59 と同じ（別の行、高い。同じ回の基準） |
| `game_tight` | あり | 0 | - |
| `game_tight_seq1` | あり | 1 | ライン順 |

各 2 回。T 行の 11 列目が充填の回数。モデル（パッチ 0001〜0051）では充填 1 回あたりの RDP の損失は、ライン順 4.5〜4.8 tick、別の行 7.2 tick（`bar_g3395`）。

## 使い方
- ROM: `task_timing_v60.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v60_NNN.txt`（300 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0051 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v31 / v55 / v59）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
