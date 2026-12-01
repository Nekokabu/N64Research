# rdp_timing v55 — SP DMA の RDRAM 側の場所と、VI オンでの損失（D）

task_timing v21 で、実タスク（F3DEX2）が RDP から奪う時間は v52 の値より多いことが分かりました: VI オフで 1 回あたり 51〜61 clk（v52 の値で計算すると約 45 clk）、
ゲームの VI モードではその約 1.4 倍（ares は 1.23 倍）。BAR のディスプレイリストと頂点（タスクが読む側）は Z バッファと同じ 1 MiB にあり、v53 の Q はカラーバッファと同じ
1 MiB しか測っていません。この ROM はその 2 点を、v52 / v53 と同じ CPU 起動の SP DMA で測ります。NTSC、8 MB、実機で 1 分以内（画面は乱れます: 正常）。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v55_NNN.txt`** です（ROM のバージョン定義から作っています）。

- リスト: `mgc_p4_4316` / `mgc_p5_5075`（640 幅、書き込みだけ）、`bar_2316`（320 幅、Z + ブレンド）、`dk64_d6373`（同）。リストは 0x700000 から読みます。
- SP DMA の条件: 読み 168 B、書き 344 B、その交互（いずれも前の転送の約 400 clk 後に起動）、読み 1024 B の連続。
- DMA の対象 64 KiB の場所: `far(0x7D0000)` / `color_mib`（カラーバッファと同じ 1 MiB）/ `depth_mib`（Z バッファと同じ 1 MiB）。
- VI: オフ / そのタイトルのモード（表示はこの ROM のバッファ）。

`D` 行: リスト, VI, 条件, 場所, アドレス, DPC_CLOCK（3 回の最小）, 転送回数, 1 回の所要 ticks, VI プローブ。
RDP が 1 回で失う clk =（clock − 同じ VI の `none` の clock）÷ 回数。

見方:
- `depth_mib` が `far` より多ければ、「DMA の読み書き先が Z バッファと同じ 1 MiB」の損失です（BAR の実タスクの読み出しがこれに当たります。DK64 は出力バッファが Z と同じ 1 MiB）。
- `game` ÷ `vi_off` が、SP DMA の損失に掛かる VI の倍率です（ares は 320×240 のモードで 1.28、MGC のモードで 1.07 を掛けています）。

`ares_reference.txt` = series v19 のハーネス（場所は区別しません）。`python3 compare.py 実機ファイル`。

作: Nekokabu <nekokabu@gmail.com>
