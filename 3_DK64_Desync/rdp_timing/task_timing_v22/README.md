# task_timing v22 — 実タスクの SP DMA の並びを、タスク抜きで RDP の横に流す

task_timing v21（BAR intro の実タスク 6 本）では、1 MiB FIFO での「RSP が横で動く分」（DP 完了 − RDP 単独）が、ares では実機の 78〜92%（VI オフ）、64〜83%（ゲームの VI モード）しかありません。
一方、CPU から起動した単独の SP DMA（rdp_timing v52〜v57: 長さ、間隔、場所、VI）は、ares（series v21）と実機でおおむね合っています。
この ROM は、**タスクが行う SP DMA の並びそのもの**（アドレス、長さ、向き、前の転送からの間隔）を小さなマイクロコード（`rsp_replay.S`）で再現し、完成済みのリストを処理する RDP の横で流します。

結果のファイル名は **`sd:/rdp_timing/task_timing_v22_NNN.txt`** です（ROM のバージョン定義から生成）。NTSC、8 MB、実機で 4〜5 分（v21 の約 1.7 倍。緑のバーが 1 条件ごとに増え、青で完了、赤はタイムアウト）。

## 行の見方（`T` 行の cpu 列）
- `idle` / `chase` / `idle+bigfifo` / `idle+bigfifo+frozen`: v21 と同じ（ゲームの FIFO、CPU 負荷あり、1 MiB FIFO、1 MiB FIFO で RDP を止めて RSP 単独 → RDP 単独）。
- `idle+replay`: 1 MiB FIFO・RDP 凍結でタスクを走らせてリストを完成させたあと、RDP の凍結解除と同時に再現マイクロコードを起動。転送はタスクと同じアドレス
  （出力の書き込みは完成済みリストを壊さないよう 0x80000 先 = 同じ 1 MiB 内にずらす）。
- `idle+replay_neutral`: 同じ並びを、すべて無関係な 64 KiB（0x480000）に対して行う。
- `idle+replay_skip`: 間隔と表の読み込み（3 KiB の DMA）だけで、転送は行わない（基準）。
- replay 系の行では t_sp = 再現にかかった時間、最後の列 = リストを作った実行の RSP 単独の ticks（両者がほぼ同じなら間隔を再現できています）。

## 読み方
`python3 compare.py 実機ファイル ares_reference.txt` が、ダンプと VI ごとに次を VI 単位で並べます。
- 実タスクが横で動く分 = `+bigfifo` − RDP 単独（RDP がコマンド待ちだった時間を含む。v21 の実機で 0.008〜0.009 VI）
- 転送だけの分 = `+replay` − `+replay_skip`、無関係な場所での分 = `+replay_neutral` − `+replay_skip`

実機で「転送だけの分 ≒ 実タスクの分 − コマンド待ち」なら、原因は転送そのもの（並び・場所の組み合わせ）で、モデルの DMA の項を直します。
転送だけの分が小さければ、原因は転送以外（RSP が走っていること、DP_END の更新、コマンド待ちの細かい構造）です。
ares（series v21）では転送だけの分 = 実タスクの分 − 0.006 VI（ares のコマンド待ち）で、再現は実タスクと一致しています。

## 表の作り方
`dmas/*.dmas`（ROM の `filesystem/` にも同じもの）は、task_timing v21 を series v20 のハーネスで `ARES_TASK_LOG=1 ARES_DMA_LOG=1` を付けて走らせた記録から `make_dmas.py` で作りました
（1 MiB FIFO・RDP 凍結の実行 = RSP 単独のときの並び。768 / 744 / 965 / 1179 / 1195 / 1092 回、180〜314 KB）。中身は転送のアドレス・長さ・向き・間隔だけで、ゲームのデータは含みません。
1008 B を超える転送（各タスク 2 回）は分割しています。間隔は「前の転送の終了から 15 + 3 × 反復回数 RSP サイクル」で再現します（ハーネスの DMA ログで較正）。
間隔が 0 の転送（タスクが転送中に次を予約したもの、各タスク 31〜131 回）は 15 サイクル後になります。

注意: この ROM の「game」は VI のモード（CTRL / 幅 / X スケール）だけがゲームと同じで、表示しているのは ROM 自身の画面（0x7xxxxx）です。

`filesystem/` のゲームのメモリイメージ（`.rdram` ほか）は同梱していません（ROM には含まれています）。作: Nekokabu <nekokabu@gmail.com>
