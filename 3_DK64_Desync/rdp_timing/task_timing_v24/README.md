# task_timing v24 — 実タスクの損失の残り: DP_END の書き込み、出力を書く場所、RDP のコマンド待ち

v23 の実機結果（`hw/task_timing_v23_ntsc_002.txt`、全 360 行で VI の起動を確認）で分かったこと:
- **RSP が動いているだけで、RDP はその時間の一定割合を失う**: VI オフで 0.74〜0.90%、BAR の VI モードで 1.26〜1.59%。空のループでも、DP_STATUS や DMA_BUSY を読むループでも同じ
  （= レジスタの読み出しではなく、RSP の実行そのもの）。series v22 のパッチ 0027 で入れました。
- 転送だけの分は VI オンでも ares と合う（実機 / ares = 0.93〜0.98）。
- 残っているのは、(1) RDP がコマンドを待つ時間（実機 0.0083 VI、ares 0.0060 VI）と、(2) 1 MiB FIFO の実タスクにだけある 0.001〜0.010 VI（VI オフ）/ 0.006〜0.008 VI（VI オン）です。

この ROM は (1) と (2) を調べます。結果のファイル名は **`sd:/rdp_timing/task_timing_v24_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、所要は v23 の約 1.1 倍（緑のバーが 1 条件ごとに増え、青で完了、赤はタイムアウト）。

## v23 からの変更
- `E` 行（`+bigfifo` の最後の実行）: RSP が止まる前に DPC_CURRENT == DPC_END だった区間（RDP が RSP を待っている）を、開始 ticks : 長さ ticks : RDP が読んだバイト数 で最大 64 個。
  ares では最初の DP_END の直後に 1 区間（約 4700 ticks）だけです。実機でどこが長いかを見ます。
- cpu 列の新しい条件（v22 の `+replay` と同じ仕組み。タスクの出力 = 0x5xxxxx への書き込みだけ扱いを変える）:
  - `idle+replay_dpend`: 出力の書き込みが終わるたびに、マイクロコードが DP_END を書く（RDP がすでに持っている値なので、リストは増えません）。F3DEX2 は出力のたびに DP_END を書きます。
  - `idle+replay_inplace`: 出力を、タスクが書いたのと同じ場所（RDP がこれから読む、すぐ先）に書く。完成済みのリストを壊さないよう、同じ範囲をいったん読んでから書き戻します。
  - `idle+replay_pairref`: 同じ「読んでから書く」を 0x80000 先で行う（`+replay_inplace` の基準）。
- `+rsp_dpstatus` / `+rsp_dmabusy` は外しました（v23 で `+rsp_spin` と同じ値と分かったため）。`+rsp_spin` は残しています。
- 表の間隔: 前の転送の終了から 19 + 3 × 反復回数 RSP サイクル（マイクロコードの分岐が増えた分、v22 / v23 の 15 から変更。ハーネスの DMA ログで確認）。

## 読み方
`python3 compare.py 実機ファイル ares_reference.txt`。v23 の列に加えて、`DP_END` = `+replay_dpend` − `+replay`、`in place` = `+replay_inplace` − `+replay_pairref`（かっこ内は `+replay_pairref` − `+replay` = 読み出しを足した分）を出します。
ares（series v22）では `DP_END` も `in place` も 0 です。実機でここに 0.001 VI 以上出れば、それが (2) の中身です。

`ares_reference.txt` = series v22 のハーネス。T 行の最後の 2 列（VI プローブ、VI 起動の試行回数。**0 の行は無効**）は v23 と同じです。
この ROM の「game」は VI のモード（CTRL / 幅 / X スケール）だけがゲームと同じで、表示しているのは ROM 自身の画面（0x731040。v23 は 0x730280）です。

`filesystem/` のゲームのメモリイメージ（`.rdram` ほか）は同梱していません（ROM には含まれています）。`dmas/` は転送のアドレス・長さ・向き・間隔だけで、ゲームのデータは含みません。作: Nekokabu <nekokabu@gmail.com>
