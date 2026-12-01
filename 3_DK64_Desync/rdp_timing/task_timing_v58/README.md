# task_timing v58

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-26

v56 と同じ測定（RDP 単独で、コマンド 1 つずつの処理時間）を、**ドンキーコング64 (J)** のリスト 4 本（v52 / v53 と同じ）で行う。

## 目的
v56 はビートルアドベンチャーレーシングのリストで、三角形はすべて 2 サイクルモードだった。DK64 は 1 サイクルモードの Z 付き三角形が中心で、スパンも長い。同じ方法で DK64 の三角形の単価を 1 個ずつ測り、モデルとの差を描画モード・スパンの幅・Z テストの結果別に出す。

## 測定
| vi 列 | 内容 |
|---|---|
| `off_tight` | VI なし |
| `game_tight` | VI あり、ROM のステータス画面（メガバイト 6）を表示、AI なし |
| `game_own_tight` | VI あり、ゲームが表示していたバッファ（メガバイト 0 = 描画先のあるメガバイト） |

どれも `idle+bigfifo+frozen`（RDP 単独）。タスク `dk_f32`、`dk_f120`、`dk_f211`、`dk_f330`、各 2 回（P 行は 2 回目のみ）。

## 実行
- **2 版目（v58b）**: 最初の版は、結果を SD に保存するところで例外画面になった（C ライブラリの FILE 管理ブロックが、ゲームのイメージを復元する範囲のヒープに取られていた）。ヒープに残るものを先に確保するよう直した。ROM のファイル名とタイトルは同じ `task_timing_v58` のまま。
- ROM: `task_timing_v58.z64`（NTSC、**8 MB 必須**、34 MB）。結果: SD の `rdp_timing/task_timing_v58_NNN.txt`（200 KB 前後の見込み）。
- タイトル → 条件ごとに緑のバー。**最初の 4 本は VI を切ったまま測るので画面は映りません** → 青で完了、赤はタイムアウト。2 分ほどです。

## 出典
- 自前の測定（task_timing v52 / v53 / v56）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
