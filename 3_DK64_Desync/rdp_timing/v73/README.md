# rdp_timing v73 — Z を使わずにカラーバッファとブレンドするスパンの横での CPU 転送の損失（Q）

v72 の結果で損失の表を DPC_PIPEBUSY から読み直したところ、表に **測定のない種類のスパン**が見つかりました。「Z なしでカラーバッファとブレンドするスパン」です。
表のその行は `no_zcmp` の値を使っていましたが、`no_zcmp`（と `1cyc_no_zcmp`）は Z の更新が残っていて、別の種類でした（私の取り違えです）。
本当に Z なしのブレンドは `op_08_plain`（テクスチャなし、幅 64 まで）しか測っていません。ゲームではこの種類が幅の広いスパンで出てきます
（DK64: フレームの 13〜17%、1 サイクルの 2 つのモード。BAR の次の場面: 6%、2 サイクルの 320 画素幅のテクスチャ矩形）。この ROM はそこを測ります。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v73_NNN.txt`**（ROM のバージョン定義から生成）。NTSC、8 MB、VI はオフのみ（画面はほぼ真っ黒です）。
20 通りで、2〜3 分の見込みです。5 分たっても終わらなければ電源を切ってファイルを送ってください（各ケースの前に保存しています）。

## 測るもの（20 通り × 負荷 6 種）
- `tri_noz_blend_tex_2cyc_w4 / 16 / 64 / 256`、`tri_noz_blend_tex_1cyc_w…`: テクスチャつき、ブレンド、Z なし（2 サイクル / 1 サイクル）
- `tri_noz_blend_plain_w64 / 128 / 256`: テクスチャなし（`op_08_plain` の幅の広い側）、`tri_noz_blend_shade_w64 / 256`: シェードつき
- `tri_dk_noz_a_w64 / 256`、`tri_dk_noz_b_w64 / 256`: DK64 の「Z なしの広いスパン」の 2 つの描画モードそのもの
- `texrect_320_bar_2cyc_blend`: BAR の次の場面の 320 画素幅のテクスチャ矩形のモード（TLUT のビットは外しています）、`texrect_320_1cyc_blend`、`texrect_320_1cyc_write_only`
- 負荷は v72 と同じ（`chase`、`chase_gap125 / 250 / 500`、`icache`、`icache_gap250`）。損失は DPC_PIPEBUSY から出します。

## 出力の読み方
`python3 compare.py 実機ファイル ares_reference.txt`（v72 と同じ形式。`ares_reference.txt` は series v24 の出力で、ares 側は DPC_CLOCK の値です）。

ゲームのデータは使いません。リストは Sync_Full で終わり、後ろに何も置いていません。

作: Nekokabu <nekokabu@gmail.com>
