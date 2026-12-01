# task_timing v23 — v22 の VI オンの行の取り直しと、「RSP が走っているだけ」の分の切り分け

v22 の実機結果で、VI オフの行から次が分かりました（`hw/task_timing_v22_ntsc_001.txt`）。
- タスクの SP DMA の並びだけを再現した分は、ares のモデルと合う（実機 / ares = 0.91〜1.01）。
- 転送をしない `+replay_skip` でも、RDP は RSP が走っている時間の約 0.9% を失う（ares にはない項。ハーネスで試すと BAR は改善、MGC・DK64 は悪化するので、何が効いているかをこの ROM で分けてから入れます）。
- RDP がコマンドを待つ時間は実機 0.0083 VI、ares 0.0059 VI。

一方、**v22 の「game」の行は、最初のダンプのゲーム FIFO の 2 条件以外で VI が効いていませんでした**（RDP 単独が VI オフと同じ値）。ROM 側で VI の起動を確かめていなかったためです。
この ROM は rdp_timing v56 / v57 と同じく、**実行のたびに CPU 側のプローブで VI が実際に読み出していることを確かめ**、だめなら最大 4 回やり直します。

結果のファイル名は **`sd:/rdp_timing/task_timing_v23_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、実機で v22 の約 1.3 倍の時間（緑のバーが 1 条件ごとに増え、青で完了、赤はタイムアウト）。

## v22 からの変更
- `T` 行の最後に 2 列追加: VI プローブ（実行前の 4096 回のライン充填の ticks）と、VI の起動に要した試行回数。**試行回数が 0 の行は VI が動いていないので無効**です。
- cpu 列の新しい条件（いずれも 1 MiB FIFO・RDP 凍結でリストを作ったあと、RDP の凍結解除と同時に起動。転送は一切しない）:
  - `idle+rsp_spin`: RSP が空のループを、タスクと同じ時間だけ回す。
  - `idle+rsp_dpstatus`: 同じ時間、毎回 DP_STATUS を読む（mfc0）ループ。F3DEX2 は出力のたびに DP のレジスタを読み、ゲームの 8 KiB FIFO では空きを待って 1 タスクに数万回読みます。
  - `idle+rsp_dmabusy`: 同じ時間、毎回 SP の DMA_BUSY を読むループ（v22 の `+replay_skip` が待ち合わせに使っている読み出し）。
  これで、v22 の 0.9% が「RSP が動いていること自体」なのか「レジスタの読み出し」なのかを分けます。
- VI の書き込み順: VI_CTRL のあとにもう一度 VI_ORIGIN を書きます（rdp_timing v56 と同じ）。VI が表示する ROM 自身の画面の位置は、VI が毎回効いていた v21 と同じに戻しました（ヘッダに位置を出します）。

## 読み方
`python3 compare.py 実機ファイル ares_reference.txt`。ダンプと VI ごとに、RDP 単独、実タスクが横で動く分（コマンド待ち）、転送だけの分（同じ場所 / 無関係な場所）、
転送なしで RSP が動く分（replay_skip / spin / dp_status / dma_busy、かっこ内はその RSP プログラムの実行時間に対する割合）を並べます。VI を確認できなかった条件は「VI NOT RUNNING」と出ます。

`ares_reference.txt` = series v21 のハーネス。表（`dmas/`）とその作り方は v22 と同じです。
この ROM の「game」は VI のモード（CTRL / 幅 / X スケール）だけがゲームと同じで、表示しているのは ROM 自身の画面（0x7xxxxx）です。

`filesystem/` のゲームのメモリイメージ（`.rdram` ほか）は同梱していません（ROM には含まれています）。作: Nekokabu <nekokabu@gmail.com>
