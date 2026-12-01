# rdp_timing v61 の解析（リストの中身と CPU 転送の損失の回帰）

- `v61_feat.txt`: rdp_timing v61 を作業ツリーのハーネスで `ARES_FEAT_LOG=1` を付けて走らせたときの `FEAT` / `FMODE` 行
  （Sync_Full ごとに、時間の内訳: スパンを Z モード・IMAGE_READ・幅で分けた合計、三角形、矩形、テクスチャロード、Set_Other_Modes の値ごとの合計）。
  このログ出力は series の 9999 には入っていません（`rdp_timing/replay_v23/harness_worktree.diff`）。
- `feat.py`: 時間配分と実機の損失を並べる。`fm.py`: 描画モードのビットごとの時間の割合。`fit3.py`: 1〜3 変数の全組み合わせの回帰（1 本抜き交差検証）。numpy が必要です。
- `modes.py リスト.bin…`: 書き出したリスト（`rdp_timing/v61` の `filesystem/*.bin`。同梱していません）の Set_Other_Modes ごとの三角形数。

- `v62_feat.txt`: rdp_timing v62 の K（37 通り）の同じログ。`joint.py`: v61 の 29 本 + v62 の 24 通りの回帰（スパンの種類・塗りつぶし・ロードなどの時間配分）。
  `fit4.py`: ロード中の損失を実測値に固定し、「塗りつぶし」と「それ以外」に分けた回帰（REPORT 追記 14 の値）。scipy が必要です。

- `v63_feat.txt`: rdp_timing v63 の同じログ。`activity.py`: 直接測った仕事ごとの損失の表（v60 / v63）をリストの時間配分で重み付けした予測と、実機（v61 / v62 / v63）の比較。

- `v61_zauto_feat.txt`、`v62_…`、`v63_…`、`v65_…`: 各 ROM を Z 通過率の固定（`T_ZPASS`）なしで走らせた同じログ（`FEAT` 行の `zpass=` が ares の推定値）。
  `activity2.py [v]`: Z つきスパンを通過 / 不通過に分けた表（v65）による予測と実機の比較（REPORT 追記 17 の表）。`activity.py` は v63 時点の表（幅で下がる値）で、参考として残しています。
- `scenes.py 実機v61 ares…`: v61 の 1 回あたりの損失を場面ごとに平均し、ares の出力（複数可）との差と 29 本の rms を出す（REPORT 追記 21）。
  `pipebusy.py 実機v61`: 実機の損失を DPC_CLOCK から / DPC_PIPEBUSY から読んだ値と、その差（負荷のループがリストの終わりに気付くまでの遅れ）。

実機の値は `../../hw/v61_ntsc_001.txt`、`v62_…`、`v63_…`、`v65_ntsc_001.txt` を読みます。

作: Nekokabu <nekokabu@gmail.com>
