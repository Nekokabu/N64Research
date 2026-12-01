# task_timing v28

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-21

Beetle Adventure Racing (J) intro の実タスク 6 本を実機で再生し、タスクを開始する VI の走査線と AI の有無による所要時間の差を測る。
v27 と同じ測定を、**VI を途中で止めない構成**でやり直す版。

## v27 からの変更
1. **VI を一度起動したら止めない。** v25（27 条件目）と v27（6 条件目）は、途中から VI が RDRAM に負荷をかけなくなり、以降の行が無効になった。
   v27 までは実行のたびに VI_CTRL = 0 → 全レジスタ書き込み → VI_CTRL 再設定を、フィールドの任意の位置で行っていた。
   v28 は次の順で測る:
   - 段階 0: VI オフのまま 6 タスク × 2 条件（`vi_off`、`vi_off+ai`）。VI のレジスタには触らない。
   - VI を 1 回だけ起動（垂直帰線中に書き込み。実機の同期タイミング + ゲームの CTRL / WIDTH / X_SCALE）。以後は VI_ORIGIN だけを帰線中に書き換える（実行前 = ゲームが表示していたバッファ、実行後 = 進み具合の画面）。
   - 段階 1: `game_own_l44`、`game_own_l333`（AI なし）。段階 2: `game_own+ai_l44`、`game_own+ai_l333`、`game_own+ai_l44_quiet`。段階 3: `game_own+ai_l150 / _l250 / _l430 / _l500`。
2. **画面が黒いままだった原因を修正。** libdragon は `display_close()` の後も垂直帰線の割り込み処理が残り、割り込みのたびに VI_H_VIDEO = 0 を書く（`src/vi.c` の blank mode）。
   v27 までは割り込みを許可している間（条件の合間）にこれで進み具合の画面が消されていた。測定中は割り込み禁止で全レジスタを書き直していたので、測定値には影響していない。
   v28 は `display_close()` の直後に VI 割り込みをマスクする。
3. 新しい条件 `_quiet`: タスクの終了を待つループが SP_STATUS / MI_INTR / AI_STATUS だけを読む（毎周 DPC_END / DPC_CURRENT を読まない）。ゲーム内ロガーの待ち方と同じ。ループの読み出しが所要時間に影響するかの確認。
4. VI の起動確認（プローブ）は画面内（半ライン 100〜170）で取る。確認できない場合はレジスタ 14 本の読み返しを `# VI registers …` 行に記録する。
5. 進み具合の表示を画面の内側に移動（左 32 画素、上 24 ライン）。条件ごとの開始行（`# start …`）を記録し、条件が終わるたびに SD に保存する。

## 実行
- ROM: `task_timing_v28.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v28_NNN.txt`。
- 画面: タイトル（4 秒）→ **黒（段階 0 の 12 条件の間）** → 緑のバーが 1 条件ごとに増える（実行中は一瞬ゲームの画面に切り替わるのでちらつく）→ 終了で青（保存失敗は黄、タイムアウトは赤）。全 66 条件。
- 途中で止まった場合も、その時点までの結果ファイルが SD に残る。

## 見るところ
`python3 compare.py 実機.txt ares_reference.txt`
- `# VI switched on:` が running か。各 T 行の後ろから 9 列目（起動確認）が 0 の行は無効。
- 各タスクの「半ライン 44 開始 − 333 開始」: v27 は s1716 だけ有効（実機 +0.0130 VI、モデル +0.0136）。
- 「ゲーム中（CPU 待機）− `game_own+ai_l44`」: ゲーム中にだけある分。ares（series v27）は +0.001 VI。
- `vi_off` の値と VI オフのプローブ値（v26 / v27 は 93216〜93243）が従来と同じか（段階 0 は libdragon のブランク状態 = CTRL 0x3302・H_VIDEO 0 のまま測る）。

## 出典
- ゲームのメモリイメージとタスクは自前のダンプ（ROM に含む。ソースの zip には含めない）。
- libdragon（https://github.com/DragonMinded/libdragon）`src/vi.c`: blank mode の動作、および「AA つきのブランクから AA なしの表示への切り替えで再現しにくい VI のクラッシュが起こり得る」旨のコメント。
- `ares_reference.txt`: ares + パッチ series v27（0001〜0033）のハーネス出力。
