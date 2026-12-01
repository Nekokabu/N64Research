# rdp_timing v69 — 止まった並びの再現（K）

v62 / v66 / v67 は実機で途中で止まりました。v68 でタイムアウトの処理を直しましたが、v68 は別の並びで完走したので、止まった原因はまだ記録できていません。
この ROM は、**v67 と v66 が止まった並びをそのまま**、直したタイムアウト処理と負荷ごとの保存を付けて流します。同時に、v66 が届かなかった版（`bar_2316`、DK64 の Z 比較オフ / Z バッファ最近）も測ります。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v69_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、実機で 2〜3 分（画面は乱れます: 正常）。VI はオフのみです。

## K: 21 通り（この順）
1. `bar_2316`、`dk64_d6373`、`dk64_s6340` × `full` / `drop_noz` / `drop_z`（v67 と同じ 9 通り）
2. `bar_s1960 full`（v67 はここで止まった）、`om_no_zcmp`、`z_near`
3. `bar_s2120` × `full` / `om_no_zcmp` / `z_near`
4. `bar_2316 full`（v62 / v66 はここで止まった）、`om_no_zcmp`、`z_near`
5. `dk64_d6373 om_no_zcmp`、`dk64_s6340 om_no_zcmp` / `z_near`

## 止まった場合
- ファイルに `# RDP TIMEOUT: DP_STATUS … START … END … CURRENT …` の行と、最後の `KC` 行（どのリストのどの負荷か）が残るはずです。そのまま送ってください。
- 完走した場合も、その結果（止まらなかったこと）が情報になります。

## 負荷（v62〜v68 と同じ）
`chase`、`chase_gap125` / `250` / `500`、`icache`、`icache_gap250`。

## 出力
`K` 行は v62〜v68 と同じ。`python3 compare.py 実機ファイル ares_reference.txt`。

## 注意
- `filesystem/*.bin` はゲームのメモリ内容を含みます（再配布しないでください）。

作: Nekokabu <nekokabu@gmail.com>
