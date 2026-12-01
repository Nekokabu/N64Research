# task_timing v21 — BAR intro 最初の場面の実タスクを実機で再生（v20b の後継）

series v18 で残っている最大の差は BAR intro の最初の場面（seg0: 実機 231 フレーム、ares 255 フレーム、−9.6%）です。実機タスクログとの突き合わせで、
- ares は RSP の完了が実機より 5〜8% 早く（軽いフレーム）、その分 RDP の残りが長い、
- BAR の RSP は 1 タスクで DPC_CURRENT を 2〜6 万回読んで 8 KiB の出力 FIFO が空くのを待っている（RSP の完了は RDP の進み方で決まる）、
- リスト単体（`bar_i2274`）と VI の係数は合っている、
ところまで分かりました。差は **RSP と RDP の結合**（RSP の立ち上がり、RDP が RSP を待つ区間、DPC_CURRENT の進み方）にあるので、ゲームの実タスクを実機で直接測ります。

v20b と同じ仕組みです: ares がグラフィックタスク開始の瞬間に書き出した RDRAM（下位 4 MiB）・DMEM・IMEM・VI / DPC レジスタを ROM が復元し、ゲームと同じように RSP を起動します。
RDRAM 上の配置（コマンド FIFO 0xFDF80、カラー / Z バッファ、VI の表示バッファ）もゲームのままです。**8 MiB 必須**、NTSC、実機で約 4 分。
画面は条件 1 つごとに緑の帯が 1 本増え、終わると青（赤 = タイムアウト、黄 = SD に書けなかった）。

結果のファイル名は **`sd:/rdp_timing/task_timing_v21_NNN.txt`** です（今回からファイル名は ROM のバージョン定義から作っています。v43〜v54 は別の版の名前で保存していました）。

## ダンプ（6 本、名前は series v18 のハーネスでのリスト番号）
| 名前 | intro のフレーム | 中身 |
|---|---|---|
| `bar_s1716` / `bar_s1727` / `bar_s1745` | 11 / 22 / 40 枚目 | 軽いフレーム。`bar_s1727` のリストは rdp_timing の `bar_i2274`（再生で ares +0.2%） |
| `bar_s1767` | 62 枚目 | 中くらい。リストは `bar_i2314` |
| `bar_s1772` | 67 枚目 | v20b の `bar_2316` と同じフレーム（v20b との突き合わせ用） |
| `bar_s1905` | 200 枚目 | 場面の終わりの重いフレーム（ares の方が遅い側） |

## 条件（各 3 回）
- FIFO: ゲームのまま（8 KiB）/ `+bigfifo`（1 MiB: RSP は RDP を待たない）/ `+bigfifo+frozen`（RSP が走る間 RDP を凍結 = RSP 単独、その後 RDP 単独）
- VI: ゲームのモード / VI オフ。CPU: `idle`（ポーリングだけ）、ゲームの FIFO では `chase`（RDRAM のポインタ追跡）も。

## 行
- `T`（v20b と同じ）: ダンプ, VI, CPU, 回, `t_sp`（RSP 停止までの ticks、1 VI = 781250）, `t_dp`（DP 割り込みまで）, `t_end`, DP 割り込み数, DPC_CLOCK, チェイスのロード数, 終了時の DPC_CURRENT, RSP 停止時の DPC_STATUS。
- `U`（v21）: 最初の DP_END 書き込みまでの ticks、RSP が動いている間に DPC_CURRENT == DPC_END だった時間（RDP がコマンド切れ）、DP_END の書き込み回数、FIFO の巻き戻し回数、RSP が渡したバイト数、RDP が読み込んだバイト数。
- `TR`（v21、各条件の最後の回）: 1/50 VI ごとの「RSP が渡したバイト数 / RDP が読み込んだバイト数」の累計。RSP の供給と RDP の消化の曲線そのものです。

見方: `python3 compare.py 実機ファイル` が、条件ごとに RSP 完了・DP 完了・RSP 単独・RDP 単独・コマンド切れ時間と、コマンドの 25 / 50 / 75 / 100% が渡された時刻 / 読み込まれた時刻を、
実機と ares（`ares_reference.txt` = series v18 のハーネス）で並べます。曲線のどこで ares が先行するかで、RSP の立ち上がり・RSP 単独の速さ・FIFO 待ちの解け方のどれが原因かが分かります。

ROM にはゲームのメモリイメージが入っています（お手元の BAR (J) から ares が書き出したもの）。ソースの zip にはイメージを入れていません。

作: Nekokabu <nekokabu@gmail.com>
