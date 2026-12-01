# task_timing v88

作成: Nekokabu <nekokabu@gmail.com>

## 目的
三角形の時間を、描画モードと高さ（ライン数）のクラスごとに測る。

task_timing v87 では、モデル（パッチ 0069）の三角形の時間が、3〜16 ラインのもので 1 個あたり 25〜60 クロック長く、2 ライン以下で 3〜12 クロック（`bar_g3395` は 53 クロック）長く、17 ライン以上は ±3.5% 以内だった。リストによる差は、三角形の描画モードの比率と対応している（`bar_g3395` の小さい三角形は IMAGE_READ なしが大半、`bar_h2414` は IMAGE_READ + Z_UPDATE が大半）。モードごとの値は v87 の 16 点からの回帰では決まらない（解が不安定）ため、モードを分けて直接測る。

## 内容
RDP 単独（完成済みのリスト）、CPU の負荷なし、RSP 停止。リストは `bar_s1716`、`bar_h2414`、`bar_g2760`、`bar_g3395`（場面 1〜4）。矩形を外し、1 つのモード・1 つのクラスの三角形だけを残す。先頭の Z バッファの消去は残る。

モードは、リスト内で直前に現れた Set_Other_Modes の下位ワードのビット 4（Z_COMPARE）、5（Z_UPDATE）、6（IMAGE_READ）で決める。BAR の三角形はすべて 2 サイクルモード。

| モード | 条件 |
|---|---|
| `a` | Z_COMPARE + Z_UPDATE + IMAGE_READ |
| `b` | Z_COMPARE + IMAGE_READ（Z_UPDATE なし） |
| `c` | Z_COMPARE + Z_UPDATE（IMAGE_READ なし） |
| `x` | それ以外（深度比較なし。`bar_h2414` に 25 個） |

| 行の接尾辞 | 残す三角形 |
|---|---|
| `_nodraw` | なし |
| `_tri` | すべての三角形（矩形なし） |
| `_a2` / `_a4` / `_a8` / `_a16` / `_abig` | モード a の 2 ライン以下 / 3〜4 / 5〜8 / 9〜16 / 17 ライン以上 |
| `_b2` … `_bbig`、`_c2` … `_cbig` | モード b、c の同じクラス |
| `_x` | モード x のすべて |

`q_off` = VI オフ、`q_game` = ゲームの VI + AI。36 行 × 4 リスト × 2 回 = 288 回（VI オフの行を 4 リスト分先に実行し、その後ゲームの VI の行）。M 行（run 0）: モード × クラスの三角形の数（a2 a4 a8 a16 abig b2 … の 20 個）とワード数（20 個）。セルの時間 =（その行の t_dp − `_nodraw` の t_dp）÷ 三角形の数。`_tri` は部分の和との一致（深度テストの相互作用）の確認用。

## モデルの予測（パッチ 0069、VI オフ、三角形 1 個あたりの RDP クロック）
| リスト | a8 | b8 | c8 |
|---|---|---|---|
| bar_s1716 | 437（18 個） | 321（43 個） | 342（36 個） |
| bar_h2414 | 551（69 個） | 470（29 個） | 505（27 個） |
| bar_g2760 | 504（15 個） | 324（45 個） | 360（38 個） |
| bar_g3395 | 827（2 個） | 359（62 個） | 362（66 個） |

全セルは `ares_reference.txt` と `tools/tt88modes.py` で計算できる。

## 使い方
- ROM: `task_timing_v88.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v88_NNN.txt`（小さい）。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0069 + ハーネス 9999、`ARES_PREFETCH=1` での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v84、v86、v87）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
