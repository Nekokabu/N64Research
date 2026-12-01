# task_timing v52

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-26

ドンキーコング64 (J) の DKTV デモのグラフィックタスク 4 本を実機で再生し、RSP / RDP の時間と、RDP の読み出し位置（DPC_CURRENT）が止まっている時間（= 1 コマンドの処理時間）をコマンドごとに記録する。task_timing v51（BAR）と同じ測定の DK64 版。

## 背景
series v35 + パッチ 0049 のモデルと実機のゲーム内ログ（`dk64_tasklog`、421 フレームの平均）:

| 項目 | 実機 | モデル | 差 |
|---|---|---|---|
| グラフィックタスクの RSP 時間（開始 → 停止） | 0.748 VI | 0.768 VI | +2.6% |
| 開始 → DP 割り込み | 2.765 VI | 2.716 VI | −1.8% |
| フレームデルタ 2 / 3 / 4 以上 | 9 / 393 / 25 | 12 / 378 / 37 | — |

ゲーム内ログはフレームごとの場面がモデルと実機で少しずれる（デルタの違いで移動量が変わる）ので、フレーム単位では比べられない。同じタスクを実機とモデルで走らせて、RSP と RDP の時間の差がタスクそのものにあるのか、ゲームの CPU 側との関係にあるのかを分ける。DK64 のリストは大きいプリミティブが中心（6000 tick 以上の停止が RDP 時間の 4 割強）で、BAR では見えなかった単価の差が 1 つずつ見える。

## 測定
| 行（vi 列） | cpu 列 | 内容 |
|---|---|---|
| `off_trace` | `idle` | VI・AI なし、実タスク、記録あり |
| `off_trace` | `idle+bigfifo+frozen` | VI・AI なし、RSP に全部書かせてから RDP 単独、記録あり |
| `game_own+aiown_l44` | `idle` | VI あり（ゲームが表示していたバッファ）、AI あり、バスに触らない待ち（基準） |
| `game_own+aiown_l44_trace` | `idle` | 同上、記録あり |
| `game_own+aiown_l44_trace` | `idle+bigfifo+frozen` | 同上、RDP 単独 |

タスク: `dk_f32`、`dk_f120`、`dk_f211`、`dk_f330`（ゲーム内ログのフレーム番号。いずれも譲りなし）。各 2 回。出力は T 行（RSP 停止 / DP 割り込みの時刻）と S 行（2000 tick 以上の停止: 始まり : 長さ : 読み出し済みバイト数）。

モデルの値（`ares_reference.txt` = パッチ 0049）: RSP 0.46〜0.62 M tick、DP 割り込み 1.28〜1.66 M tick（VI なし）/ 1.43〜1.86 M tick（VI あり）。

## BAR 版（v51）との違い
- ゲームのイメージが 8 MiB。ROM 自身は 0x600000〜0x73FFFF（4 本のタスクが触らない範囲。ares で SP DMA・カラー / Z / テクスチャ画像・出力バッファ・VI の原点を確認）に置き、そこだけ復元しない。スタックも自前（`stack.S`。libdragon のスタックがある RDRAM の末尾は、ゲームがタスクに読ませる行列を置いている）。
- ゲームの出力バッファは 196 KiB で、リスト（180〜200 KiB）は 1 回折り返す。`+bigfifo+frozen` は出力バッファを 0x100000〜0x29FFFF（ゲームのコード領域。タスクは読まない）に移す。
- AI はゲームのバッファではなく ROM 自身のメモリから無音を再生する（`aiown`）。
- Q 行（RSP の書き込みの記録）は出さない。

## 実行
- ROM: `task_timing_v52.z64`（NTSC、**8 MB 必須**、34 MB）。結果: SD の `rdp_timing/task_timing_v52_NNN.txt`（約 110 KB）。
- タイトル → 条件ごとに緑のバー。**最初の 8 本は VI を切ったまま測るので画面は映りません**（そのあと VI を入れ、ゲームの画面が映ってちらつきます）→ 青で完了、赤はタイムアウト。1 回の測定の前に 7 MB を読み込むので、全体で 2〜3 分です。
- 起動直後に `heap reaches ...: too high` と出て止まった場合は、その表示を教えてください（ROM 自身のメモリが想定より上に伸びた場合の安全装置です）。

## 比較
`python3 compare.py task_timing_v52_001.txt [-v]`
- 行ごとの RSP 停止 / DP 割り込み（実機 | モデル | 差）、条件ごとの停止の数・合計・最長。`-v` で 6000 tick 以上の停止を 1 つずつ対応づけて表示。

## 出典
- 自前の測定（`dk64_tasklog` hw_002、task_timing v21〜v51）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
