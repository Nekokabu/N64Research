# task_timing v70

作成: Nekokabu <nekokabu@gmail.com>

## 目的
1. **データの充填の歩き方と領域**: ロードや設定のコマンドの横での行順のデータ充填は、v60（この ROM のヒープの 64 KiB をポインタの鎖でたどる）では RDP の損失 0、v64〜v66（1 MB を 16 バイトずつ進む）では 3〜5 クロックだった。違いが「歩き方」（鎖 / アドレス計算）か「領域」（64 KiB / 1 MB、メガバイト 7 / 4）かを分ける。
2. **ループ 1 周の時間**: 充填ありの行では、実機の 1 周がモデルより 0.6〜2.2 tick 長い（v59、v60、v69）。充填の回数がモデルで 1〜5% 多くなり、リスト全体の比較を狂わせる。充填なしの周回数はこれまで数えていなかったので、T 行の最後の列に周回数を出す。

## 内容
ビートルアドベンチャーレーシング (J) の 3 本（`bar_g3395`、`bar_g2760`、`bar_f120`）。RDP 単独、コマンド 1 つずつ。充填は 1 周に 1 回。

| 行 | VI | 充填 |
|---|---|---|
| `off_tight` | なし（VI_CTRL = 0） | なし（基準） |
| `off_tight_seq1` | なし | ヒープの 64 KiB、鎖（v60 と同じ） |
| `off_tight_a64@7` | なし | 同じ 64 KiB、アドレス計算で 16 バイトずつ |
| `off_tight_d16@7` | なし | メガバイト 7 の 1 MB、16 バイトずつ |
| `off_tight_c64@4` | なし | メガバイト 4 の 64 KiB（0x450000）、鎖 |
| `off_tight_d16@4` | なし | メガバイト 4 の 512 KiB、16 バイトずつ（v64 と同じ） |
| `game_tight` | ゲームの VI + AI | なし |
| `game_tight_seq1` | ゲームの VI + AI | ヒープの 64 KiB、鎖 |

各 2 回、48 行。

## 使い方
- ROM: `task_timing_v70.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v70_NNN.txt`（400 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0057 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v59〜v69）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
