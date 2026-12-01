# task_timing v59

作成: Nekokabu <nekokabu@gmail.com>

## 目的
CPU のメモリアクセス（データキャッシュの充填）が RDP から奪う時間を、**コマンド 1 つずつ**測る。

v55 では、CPU の充填による RDP の遅れが、大きいプリミティブの区間ではモデルと一致（実機 +34.7%、モデル +33.8%）し、小さい三角形の区間では実機がモデルの 0.6〜0.8 倍だった。v56〜v58 で三角形の単価そのものは合計 −1〜−2% まで合っていることが分かったので、軽いフレームでモデルが遅い原因はこの「遅れの課金」にあると見ている。区間ではなくコマンドの種類ごとの値を直接測り、モデルの課金を種類別にする。

## 内容
v56 と同じ測定（RDP 単独、DPC_CURRENT だけを読む密なループ、P 行）に、読み出しの間のキャッシュ充填を加えた行を足した。タスクは v56 と同じビートルアドベンチャーレーシング (J) の 3 本（`bar_g3395`、`bar_g2760`、`bar_f120`）。

| 行 | VI | 1 周あたりの充填 |
|---|---|---|
| `off_tight` | なし | 0（v56 と同じ。再現性の確認） |
| `off_tight_fill1` | なし | 1 |
| `off_tight_fill4` | なし | 4 |
| `game_tight` | あり | 0 |
| `game_tight_fill1` | あり | 1 |

各 2 回。T 行の「chase loads」の列が充填の回数。モデル（パッチ 0050）では充填 1 回 / 周で RDP の時間 +22%、4 回 / 周で +38%（リストによらずほぼ同じ）。

## 使い方
- ROM: `task_timing_v59.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v59_NNN.txt`（250 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0050 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v55 / v56 / v57 / v58）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
