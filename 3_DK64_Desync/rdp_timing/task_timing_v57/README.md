# task_timing v57

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-26

v56 と同じ測定（RDP 単独で、コマンド 1 つずつの処理時間）を、ビートルアドベンチャーレーシング (J) の**別の 5 本のリスト**で行う。

## 目的
v56 の 3 本（三角形 1814 個）から、三角形の単価の差を描画モード・スパンの幅・Z テストの結果別に求めた（例: 1 画素のスパンは実機が 5〜10 クロック安い、隠れたスパンは 6 クロック高い、色を読む Z 付きの 3〜16 画素は 8〜11 クロック高い）。この補正を入れると、v56 の 3 本は主なクラスが ±3% に収まる。同じ補正が**合わせるのに使っていないリスト**でも成り立つかを確認する。

## 測定
タスク: `bar_g3022`、`bar_g3432`（v54 の軽いフレーム）、`bar_s1716`、`bar_f135`、`bar_f146`（v51 のフレーム）。行は v56 と同じ `off_tight`（VI なし）と `game_tight`（VI あり、AI なし）、各 2 回。P 行の最初の `0.n` は、最初の読み出しまでに進んでいた語数。

## 実行
- ROM: `task_timing_v57.z64`（NTSC、8 MB 必須、21 MB）。結果: SD の `rdp_timing/task_timing_v57_NNN.txt`（200〜250 KB の見込み）。
- タイトル → 条件ごとに緑のバー。**最初の 5 本は VI を切ったまま測るので画面は映りません** → 青で完了、赤はタイムアウト。1〜2 分です。

## 出典
- 自前の測定（task_timing v51 / v54 / v56）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
