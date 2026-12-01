# rdp_timing v57 — SP DMA の RDRAM 側の場所と連続転送（F）。VI オン、起動確認つき

v56 で、単独の SP DMA が VI オンで失わせる分は 320×240 のモードで ×1.19〜1.28 と分かりました（ares series v20 に反映）。
一方、BAR intro の実タスク（task_timing v21）では「RSP が横で動く分」が VI オンで ×1.33〜1.64 になっており、差が残っています。
実タスクの転送は (1) ディスプレイリストや頂点を **Z バッファと同じ 1 MiB** から読み、(2) **間を空けずに連続**します。
v55 はこれを測るはずでしたが、BAR / DK64 の VI オンの行が無効でした。この ROM で測り直します。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v57_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、実機で 2〜3 分（画面は乱れます: 正常）。

- リスト: `mgc_p4_4316` / `mgc_p5_5075` / `bar_2316` / `dk64_d6373`（0x700000 から読む）。
- VI: `vi_off` / `game`（そのタイトルのモード、表示はコンソール画面のバッファ）/ `game_vi_dma_mib`（同じモードで、**VI が DMA の対象と同じ 1 MiB を表示**）。
- DMA の対象 64 KiB の場所: `other_mib`（リストが使わない 1 MiB）/ `color_mib`（カラーバッファと同じ 1 MiB）/ `depth_mib`（Z バッファと同じ 1 MiB）。
- 条件: `rd168_gap400` / `wr344_gap400` / `rd168_wr344_gap400`（前の転送の約 400 clk 後に起動）、`rd168` / `wr344` / `rd1024`（連続）。

`F` 行: リスト, VI, 条件, 場所, アドレス, VI_ORIGIN, DPC_CLOCK（3 回の最小）, 回数, 1 回あたりの busy ticks, VI プローブ, VI 起動の試行回数（**0 の行は VI が動いていないので無効**）。
RDP が 1 回で失う clk =（clock − 同じ VI の `none` の clock）÷ 回数。

`ares_reference.txt` = series v20 のハーネス。`python3 compare.py 実機ファイル ares_reference.txt`。
ares 側は MGC の 2 本の VI オンの行で試行回数が 0 と出ます（ares の CPU 側プローブは MGC の VI モードに反応しないため。実機では v56 で +1.2〜1.3% でしきい値 +0.8% を超え、全行 1 回で起動しました）。

作: Nekokabu <nekokabu@gmail.com>
