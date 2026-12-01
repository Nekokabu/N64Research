# task_timing v64

作成: Nekokabu <nekokabu@gmail.com>

## 目的
v63 のやり直し。v63 は 2 回とも「VI なし」の状態で何かがバスを使っていた（起動時のプローブが 96,7xx tick、それまでの ROM はすべて 93,6xx。VI なしの行で RDP の描画が 3〜4% 遅い）。v62 を再実行すると 93,6xx に戻るので、ROM に依存する。libdragon の `display_close` の後の VI（VI_CTRL = 0x3302、H_VIDEO = 0）が完全には止まっていないと見ている。

## 内容
1. 起動時に、プローブ（データキャッシュの充填 4096 回の時間）を 2 つの状態で測る。結果ファイルの `# v64:` の行に出る。
   - `display_close` が残した状態（4 回 + メガバイト 4 の鎖で 1 回）
   - VI_CTRL = 0 を垂直帰線期間に書いた状態（同じく 4 回 + 1 回）
2. VI なしの行はすべて VI_CTRL = 0 の状態で測る。
3. 行は v63 と同じ（メガバイト別のデータ充填）。

| 行 | VI | 充填の場所 |
|---|---|---|
| `off_tight` | なし | なし |
| `off_tight_d16@4` | なし | メガバイト 4（誰も使わない。基準） |
| `off_tight_d16@0` | なし | メガバイト 0（ゲームのコード） |
| `off_tight_d16@1` | なし | メガバイト 1（カラーバッファ） |
| `off_tight_d16@3` | なし | メガバイト 3（Z バッファ） |
| `off_tight_d16@5` | なし | メガバイト 5（コマンドリストと同じ） |
| `game_tight` | あり | なし |
| `game_tight_d16@1` | あり | メガバイト 1 |

各 2 回。起動直後、VI を止めた後の待ちで数秒かかることがある。

## 使い方
- ROM: `task_timing_v64.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v64_NNN.txt`（400 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0054 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v62 / v63 とその再実行）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
