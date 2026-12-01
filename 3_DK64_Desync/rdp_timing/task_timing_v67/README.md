# task_timing v67

作成: Nekokabu <nekokabu@gmail.com>

## 目的
RSP のタスクが動いている間に、RDP がコマンド 1 つあたりどれだけ遅くなるかを直接測る。

これまでの確認で、RSP 単独・RDP 単独の再生はモデルと ±1% で合うが、**両方を同時に動かすと軽いフレームでモデルが 1〜2% 遅い**（task_timing v51 / v54 の再計算）。ゲーム内でも RSP の時間がモデルで 1.4〜2.7% 長い（BAR）。RSP が動いている間の RDP への課金（RSP の DMA とメモリアクセス）が過大と見ている。モデルは、RSP が動いている間の RDP の時間を VI なしで +11%、VI ありで +16% としている（コマンドの種類によらず一律）。

## 内容
ビートルアドベンチャーレーシング (J) の 3 本。DPC_CURRENT だけを読む密なループで、コマンド 1 つずつの時間を記録する。

| 行 | VI | RSP |
|---|---|---|
| `off_tight` | なし | RSP のタスクが終わってから RDP を動かす（RDP 単独。基準） |
| `off_tight_task` | なし | RSP のタスクと RDP を同時に動かす（出力は 1 MiB のバッファ。RSP は RDP を待たない） |
| `game_tight` | あり | RDP 単独 |
| `game_tight_task` | あり | 同時 |

各 2 回。`_task` の行は、RSP が止まるまでの間に RDP が処理したコマンドを、同じコマンドの RDP 単独の時間と比べる。

## 使い方
- ROM: `task_timing_v67.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v67_NNN.txt`（200 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0055 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v51 / v54 / v56〜v66）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
