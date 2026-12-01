# task_timing v51

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-24

実タスク（BAR intro のグラフィックタスク 4 本）の実行中、RDP の読み出し位置（DPC_CURRENT）が止まっている時間（= 1 コマンドの処理時間）を、条件を 1 つずつ外して測る。

## 背景
task_timing v50 で、実機の DPC_CURRENT は処理中のコマンドの間は動かず、段になって進むことが分かった（パッチ 0047 でモデルに反映）。段ごとに実機とモデルを並べると、タスク全体の時間は ±0.5% で合うのに、**大きいプリミティブだけ実機のほうが長い**。

| 対象（v50、実機 → モデル） | 差 |
|---|---|
| フレーム先頭の画面クリア 2 回（合計、開始〜終了） | 実機 48100〜50900 tick 以上、モデル 43400（+11% 以上） |
| 大きい三角形（6000 tick 以上の停止） | モデルが 4〜13% 短い |

F3DEX2 はこの停止の間、譲り要求を見ずに待つので、BAR の「譲り要求 → 譲り完了」がモデルで 26% 短い原因になっている。v50 の記録は「32 バイト進むか 2000 tick たつごと」だったので、停止の始まりが 2000 tick の幅でしか分からなかった。

## 測定
停止（2000 tick 以上）を 1 つずつ、ポーリング 1 周（約 60 tick）の精度で記録する（S 行: 始まり : 長さ : 読み出し済みバイト数）。

| 行（vi 列） | cpu 列 | 外したもの |
|---|---|---|
| `off_trace` | `idle` | VI（映像の読み出しなし）、AI |
| `off_trace` | `idle+bigfifo+frozen` | VI、AI、RSP（リストを全部書かせてから RDP だけ動かす） |
| `game_own+ai_l44`（記録なし） | `idle` | 基準（バスに触らない待ち） |
| `game_own+ai_l44_trace` | `idle` | なし（v50 と同じ行） |
| `game_own+ai_l44_trace_slow` | `idle` | ポーリングのレジスタ読み出しの 9 割（1 周 600 tick） |
| `game_own+ai_l44_trace` | `idle+bigfifo+frozen` | RSP |
| `game_own+ai_l44_trace_slow` | `idle+bigfifo+frozen` | RSP、レジスタ読み出しの 9 割 |

タスク: `bar_s1716`、`bar_f120`、`bar_f135`、`bar_f146`。各 2 回。Q 行（v50 と同じ形式）は `off_trace` と `_trace` の `idle` のみ。

モデルの値（`ares_reference.txt` = パッチ 0047）: 画面クリア 2 回の合計は VI なし 38400〜38550 tick、VI あり 43000〜43700 tick。RSP の有無、ポーリングの速さではほとんど変わらない（±1%）。実機がどの条件で長くなるかで、不足している項が分かる。

## 実行
- ROM: `task_timing_v51.z64`（NTSC、8 MB 必須、17 MB）。結果: SD の `rdp_timing/task_timing_v51_NNN.txt`（約 250 KB）。
- タイトル → 条件ごとに緑のバー。**最初の 8 本は VI を切ったまま測るので画面は映りません**（そのあと VI を入れ、ゲームの画面が映ってちらつきます）→ 青で完了、赤はタイムアウト。2 分ほどです。

## 比較
`python3 compare.py task_timing_v51_001.txt [-v]`
- 条件ごとに、停止の数と合計、最長、画面クリア 2 回（15000 tick 以上の最初の 2 つ）を、実機 | モデル | 差で表示。`-v` で 6000 tick 以上の停止を 1 つずつ対応づけて表示。
- 末尾の「by condition」が条件別のまとめ（クリア 2 回の合計と停止の合計）。

## 出典
- 自前の測定（task_timing v21〜v50、`bar_tasklog` hw_005）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
