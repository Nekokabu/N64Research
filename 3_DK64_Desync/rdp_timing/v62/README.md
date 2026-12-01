# rdp_timing v62 — CPU 転送の損失を下げているのは、リストのどの性質か（K, L）

v61 で、CPU のキャッシュライン転送 1 回で RDP が失う clk は場面ごとにまとまることが分かりました（まばらなデータ充填で、BAR の最初の場面 9.9、MGC の書き込みのみのパート 9.7 に対し、
BAR の次の場面 8.8、DK64 8.7、MGC のブレンドのパート 9.0 clk）。リストの中身との回帰では、**アルファ比較**（BAR の次の場面は時間の 31%）、**ATOMIC_PRIM**（DK64 は 76%）、
**Z なしのブレンド**（MGC p2 / p3 は 61%）の 3 つが最もよく説明しましたが、これは統計上の対応で、因果は未確認です（DK64 だけが ATOMIC_PRIM を使うので、DK64 のほかの性質と区別できません）。
この ROM は、**同じリストでその 1 点だけを変えて**測ります。

結果のファイル名は **`sd:/rdp_timing/rdp_timing_v62_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、実機で 2〜3 分（画面は乱れます: 正常）。VI はオフのみです。

## K: ゲームのリスト 8 本、37 通り
すべての Set_Other_Modes の 1 ビットだけを変えた版（`om_*`）と、テクスチャのロードを no-op にした版（`no_load`）を、元のまま（`full`）と並べます。
| リスト | 変えるもの |
|---|---|
| `dk64_d6373`, `dk64_s6340` | `om_no_atomic`（ATOMIC_PRIM オフ）、`om_2cyc`（1 サイクルを 2 サイクルに）、`om_no_aa`、`om_no_imrd`、`no_load` |
| `bar_s1960`, `bar_s2120`（次の場面） | `om_no_acmp`（アルファ比較オフ）、`om_no_aa`、`om_no_imrd`、`om_atomic`（ATOMIC_PRIM オン）、`om_no_tlut` |
| `bar_2316`（最初の場面） | `om_atomic`、`om_acmp_on`（アルファ比較オン）、`om_no_aa`、`om_no_imrd` |
| `bar_s1716`（最初の場面、軽いフレーム） | `om_atomic`、`no_load` |
| `mgc_p3_2555`（ブレンド） | `om_no_imrd`、`om_atomic` |
| `mgc_p4_4316`（書き込みのみ） | `om_atomic` |

## L: 合成三角形（v60 と同じ配置、幅 4 / 16 / 64）
`base` / `base_atomic` / `base_acmp`（アルファ比較、全画素通過）/ `base_acmp_alpha0`（テクスチャのアルファを 0 にして全画素不通過）/ `1cyc_base` / `1cyc_atomic` / `no_zcmp` / `no_zcmp_acmp_alpha0`。
アルファ比較で画素が落ちたかどうかは、負荷なしの DPC_CLOCK（`none` の行）が `base` より短くなるかで分かります。

## 負荷（64 KiB、リストが使わない 1 MiB。L は 0x600000）
- `chase`: データキャッシュ充填を連続で
- `chase_gap125` / `chase_gap250` / `chase_gap500`: データキャッシュ充填を約 125 / 250 / 500 CPU サイクルに 1 回。
  v61 で、まばらな行には「転送の回数によらず 1 回の実行で失う分」（0〜6000 clk、ares にも同程度）が乗ることが分かったので、3 つの頻度の傾きから 1 回あたりの損失を出します（`compare.py` の `sparse`）。
- `icache`: 命令キャッシュ充填を連続で
- `icache_gap250`: 命令キャッシュ充填を約 250 CPU サイクルに 1 回（新規。生成コードの各ラインに待ちループを入れ、64 ラインごとに戻る）

## 出力
`K` 行: リスト, 変種, 負荷, 負荷のアドレス, DPC_CLOCK（3 回の最小）, 回数, 1 回あたりの損失 clk, 負荷を回した COP0 tick, DPC_PIPEBUSY, DPC_TMEM, DPC_BUFBUSY, リストの COP0 tick, VI プローブ。
`L` 行: ケース, 幅, 負荷, DPC_CLOCK, 回数, 1 回あたりの損失 clk。
`python3 compare.py 実機ファイル ares_reference.txt` で、変種ごとの損失と `full`（L は元のケース）に対する比を並べます。ares（series v23）はどの変種でも連続のデータ充填 10.0〜10.2、命令充填 6.2〜7.1 clk で、まばらな行の傾きは K で 9.7〜10.2、L で 9.9〜10.8 clk（回数の少ない no_zcmp 幅 4 / 16 が上端）です。

## 注意
- `filesystem/*.bin` はゲームのメモリ内容を含みます（再配布しないでください）。
- モードを変えた版は絵が元と変わります（測定用）。

作: Nekokabu <nekokabu@gmail.com>
