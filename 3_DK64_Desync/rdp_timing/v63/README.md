# rdp_timing v63 — RDP が 1 種類の仕事だけをしているときの、CPU 転送の損失（M）と、v62 で届かなかったリスト（K）

v62（24 / 37 通りで停止）で、次のことが実測で分かりました。
- **テクスチャロードの間は、CPU 転送の損失が小さい**: DK64 のリストからロードを抜くと、1 回の損失が 8.1 → 9.0 clk に上がります（ロードは時間の 18〜19%。ロード中の損失は約 4 clk）。
- アルファ比較・TLUT・AA は損失に関係しません。ATOMIC_PRIM は 3〜4% だけです（v61 の回帰の「アルファ比較」「ATOMIC_PRIM」は原因ではありませんでした）。
- IMAGE_READ を切ると損失が下がります（BAR の次の場面で 0.8 倍）。

53 本の回帰では、もう 1 つ **塗りつぶし矩形の間の損失が大きい**（約 22 clk）と出ますが、これは直接測っていません。
この ROM は、RDP が 1 種類の仕事だけをするリストで、仕事ごとの損失を直接測ります。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v63_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、実機で 2 分前後（画面は乱れます: 正常）。VI はオフのみです。

## M: 1 種類の仕事だけのリスト（17 本。カラー 0x300000、Z 0x400000、コマンド 0x700000、テクスチャは 0 番の 1 MiB、負荷 0x600000）
| 名前 | 中身 |
|---|---|
| `fill_320x240` / `fill_32x240` | 塗りつぶし矩形 320×240 を 20 個 / 32×240 を 200 個 |
| `load_block_2048B` / `load_block_512B` | Load_Block 2048 バイトを 1000 回 / 512 バイトを 3000 回 |
| `load_tile_32x32` / `load_tlut_256` | Load_Tile 32×32（RGBA16）を 1000 回 / Load_TLUT 256 エントリを 2000 回 |
| `texrect_1cyc_32x32` / `texrect_copy_32x32` | テクスチャ矩形 32×32 を 2100 個（1 サイクル書き込みのみ / コピーモード） |
| `state_commands` | Set_Prim_Color / Set_Env_Color を 50000 個（短いリストなので、まばらな行の精度は低い） |
| `tri_base_w8` / `w32`、`tri_no_imrd_*`、`tri_no_zcmp_*`、`tri_op_08_plain_*` | v60 の三角形（Z 比較 + 更新 + ブレンド / IMAGE_READ なし / Z 比較なし / テクスチャ・Z なし）、幅 8 と 32。v60 は連続の負荷だけだったので、まばらな負荷で測り直す |

## K: ゲームのリスト 13 通り（v62 が届かなかった分 + ロードなし）
`bar_2316`（full / no_load / om_no_imrd / om_atomic）、`bar_s1716`（full / no_load）、`mgc_p2_1802`（full / no_load / om_no_imrd）、`mgc_p3_2555`（full / om_no_imrd）、`mgc_p4_4316`（full / no_load）。
v62 で関係がないと分かったアルファ比較・AA・TLUT の版は外しました。

## 負荷（v62 と同じ）
`chase`、`chase_gap125` / `250` / `500`（3 点の傾きが `compare.py` の `sparse`）、`icache`、`icache_gap250`。

## v62 の停止への対策
v62 は実機で `bar_2316` の 4 通り（full / om_atomic / om_acmp_on / om_no_aa）のどこかで止まり、最後の保存（24 通り目）までしか残りませんでした（ares では最後まで走ります。原因は未特定）。
- v63 は **各リストの前に「開始」行（`MS` / `KS`）を書いて保存し、各リストの後にも保存**します。止まった場合は、最後の `MS` / `KS` 行がそのリストです。
- 重要な M を先に測ります。`om_acmp_on`（v62 で初めて使った版）は外しました。
- もし止まったら、画面の最後の行（`K  n/13  リスト名  変種`）を教えてください。

## 出力
`M` 行: 名前, 負荷, DPC_CLOCK（3 回の最小）, 回数, 1 回あたりの損失 clk, DPC_TMEM。`K` 行は v62 と同じ。
`python3 compare.py 実機ファイル ares_reference.txt`。ares（series v23）はどのリストでも連続のデータ充填 10.0〜10.2、命令充填 6.2〜6.9 clk です（`state_commands` を除く）。

## 注意
- `filesystem/*.bin` はゲームのメモリ内容を含みます（再配布しないでください）。

作: Nekokabu <nekokabu@gmail.com>
