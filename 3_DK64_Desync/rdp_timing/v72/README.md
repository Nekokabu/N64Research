# rdp_timing v72 — 仕事ごとの CPU 転送の損失を DPC_PIPEBUSY で取り直す（M / N / P）

これまでの「CPU のキャッシュ充填 1 回で RDP が失う clk」は DPC_CLOCK から読んでいましたが、DPC_CLOCK には「負荷のループがリストの終わりに気付くまでの遅れ」が入っていました（REPORT 追記 21）。
実機の DPC_PIPEBUSY は RDP が終わると止まるので、この ROM は v63〜v65 の合成リストの系列（M / N / P）をそのまま流し、**全行に DPC_PIPEBUSY と、そこから出した損失**を記録します。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v72_NNN.txt`**（ROM のバージョン定義から生成）。NTSC、8 MB、VI はオフのみ（画面はほぼ真っ黒です）。
v63〜v65 の 3 本分なので、6〜8 分かかる見込みです。10 分たっても終わらなければ電源を切ってファイルを送ってください（各ケースの前に保存しています）。

## 測るもの（v63〜v65 と同じ内容）
- M（17 通り）: 塗りつぶし 320×240 / 32×240、Load_Block 2048 B / 512 B、Load_Tile、Load_TLUT、テクスチャ矩形（1 サイクル / コピー）、状態コマンド、三角形 4 種 × 幅 8 / 32
- N（21 通り）: Z つき三角形の幅 64〜256、書き込みだけ、Z なしのブレンド、不通過、塗りつぶし 64 / 128 / 320 幅 ほか
- P（17 通り）: 全画素が Z テストを通過する三角形（幅 4〜256、BAR / DK64 の描画モード）
- 負荷は `chase`、`chase_gap125` / `250` / `500`、`icache`、`icache_gap250`（負荷は 0x600000、リストが使わない 1 MiB）

## 変えたところ
- 各行の最後に 2 列追加: その実行の DPC_PIPEBUSY、DPC_PIPEBUSY から出した 1 回あたりの損失。
- 3 回の実行のうち、**DPC_PIPEBUSY が最小の実行**を採ります（これまでは DPC_CLOCK が最小の実行）。
- ゲームのデータは使いません（この zip にゲームのメモリ内容は含まれません）。合成リストは Sync_Full で終わっていて、後ろに何も置いていません。

## 出力の読み方
`python3 compare.py 実機ファイル ares_reference.txt`: ケースごとに、DPC_PIPEBUSY から / DPC_CLOCK からの損失を並べます。
`ares_reference.txt` は series v24 の出力です。ares は DPC_PIPEBUSY を数えていないので（0 を返す）、ares 側は DPC_CLOCK の値です。

作: Nekokabu <nekokabu@gmail.com>
