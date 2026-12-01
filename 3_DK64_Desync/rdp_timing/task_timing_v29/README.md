# task_timing v29

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-21

Beetle Adventure Racing (J) intro の実タスク 6 本を実機で再生し、**CPU が RSP の終了を待つ方法**によるタスクの所要時間の差を測る。

## 目的
v28（`hw/task_timing_v28_ntsc_001.txt`）で次のことが分かった。
- 同じフレームが、ゲーム中（ロガー、CPU 待機）では、同じ VI の表示先・AI・開始走査線で再生したときより 0.011〜0.024 VI（1.5〜2.0%）長い。ares にはこの差がない（+0.001 VI）。
- 再生の待ちループから DPC_END / DPC_CURRENT の読み出しを外す（`_quiet`）と、タスクが 0.2〜0.4% 短くなる。つまり CPU が RCP のレジスタを読むだけでタスクの時間が変わる。
- ゲーム内ロガーの CPU 待機は「SP_STATUS を読み続けるだけのループ」である。

v29 は「ゲーム中にだけある分」が、この待ちループ（SP_STATUS の連続読み出し）によるものかを直接確かめる。全行が `game_own+ai_l44`（VI はゲームが表示していたバッファ、AI あり、半ライン 44 で開始）で、待ち方だけを変える。

| vi 列の接尾辞 | CPU の待ち方 |
|---|---|
| （なし） | v28 と同じポーリング（1 周に SP_STATUS、MI_INTR、DPC_END、DPC_CURRENT、AI_STATUS） |
| `_quiet` | v28 と同じ（SP_STATUS、MI_INTR、AI_STATUS） |
| `_spin_sp` | ゲーム内ロガーと同じループ（`lw SP_STATUS / andi / beqz`。Count で 0.01 VI 待ってから） |
| `_spin_none` | バスに一切触らない（RSP の break で SP 割り込みを立て、Cause レジスタを mfc0 で見る） |
| `_spin_spstatus` `_mi` `_dpc` `_vi` `_ai` `_pi` | 上の Cause ループ 1 周につき SP_STATUS / MI_INTR / DPC_STATUS / VI_V_CURRENT / AI_STATUS / PI_STATUS を 1 回読む |
| `_spin_ram` | 同、RDRAM 0x480000（どこも使っていない 1 MiB）をキャッシュなしで 1 回読む |

`_spin` の行は T 行の「chase loads」列にループの周回数が入る（U / TR 行はない）。

## 実行
- ROM: `task_timing_v29.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v29_NNN.txt`。全 66 条件。
- VI の扱いは v28 と同じ（最初に 1 回だけ起動して止めない）。VI オフの行はない。
- 画面: タイトル（4 秒）→ 緑のバーが 1 条件ごとに増える（実行中は一瞬ゲームの画面）→ 終了で青（保存失敗は黄、タイムアウトは赤）。

## 見るところ
`python3 compare.py 実機.txt ares_reference.txt`
- 各タスクの最後の行「in the game minus the _spin_sp row」: 0 に近ければ、ゲーム中にだけある分はロガーの待ちループによるもの。
- `_spin_none` との差: レジスタごとの読み出し 1 回あたりの影響（周回数で割る）。
- ares（series v27）は CPU のレジスタ読み出しを RSP / RDP の時間に反映していないので、全行ほぼ同じ値になる。

## 出典
- ゲームのメモリイメージとタスクは自前のダンプ（ROM に含む。ソースの zip には含めない）。ゲーム中の値は自前のロガー（`bar_tasklog`、`hw/bar_tasklog_hw_006` / `hw_008`）。
- `ares_reference.txt`: ares + パッチ series v27（0001〜0033）のハーネス出力。
