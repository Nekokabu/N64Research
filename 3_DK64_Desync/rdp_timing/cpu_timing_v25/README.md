# cpu_timing v25

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-23

`osWritebackDCacheAll` を、ゲーム（BAR）が残すデータキャッシュの状態そのままで測る。RCP は停止、VI_CTRL = 0。

## 背景（ロガー v6 の実機結果）
「オーディオタスク終了 → グラフィックタスクの読み込み」を 6 つに分けた結果（CPU 待機版、Count の tick、実機 | モデル）:

| 部分 | 実機 | モデル | 差 |
|---|---|---|---|
| オーディオ終了 → スレッド切り替え開始 | 731 | 763 | +32 |
| コンテキスト復帰 | 826 | 802 | −23 |
| 復帰 → osWritebackDCacheAll | 2753 | 2777 | +23 |
| **osWritebackDCacheAll** | **3285** | **3649** | **+364（+11%）** |
| 戻り → osSpTaskLoad | 226 | 238 | +12 |
| osSpTaskLoad → 開始 | 1600 | 1615 | +15 |

差は `osWritebackDCacheAll` だけにある（通常版も同じ: +339）。v24 の「全ライン同じ状態」のループは実機と合っているので、合っていないのは**ゲームの状態の並び**。モデルで見ると、512 本すべて有効で、汚れた 156 本が 1〜14 本の連なり 49 個になっている。v24 には「汚れたラインが数本続いて、きれいなラインに戻る」形が無かった。

## 測定（W 行、19 ケース × 3 回）
ゲームと同じループ（`cache 0x01, 0(t0); sltu; bnez; addiu` を 512 周）を COP0 Count で計時。
- `game`: モデルから取ったゲームのキャッシュの状態（512 本のアドレスと汚れ）を、ゲームと同じアドレスで再現。汚れたラインは「読んで同じ値を書く」ので、メモリの内容は変えない。
- `run<k>_<p>`: p 本ごとに k 本続けて汚れ、残りはきれい（k = 2 / 3 / 4 / 6 / 8 / 12 / 16 / 32）。`_sc` は 1 本ごとに別の 2 KiB の行。
- `dirty_alt45`: 全部汚れ、4 番と 5 番のメガバイトを交互。
- v24 と同じ 3 ケース（再現の確認）。

モデルの値（nop のループを超える 1 周あたりのサイクル）: game 9.06、run2_16 6.96、run4_16 8.37、run8_16 11.08、run8_32 8.60、run16_32 11.37、run32_64 11.46。実機の `game` が 7.6 前後なら、ロガーの差（約 730 サイクル）と合う。`run` の列で、連なりの何本目から待ちが出るか（ライトバッファの深さ）が分かる。

## 実行
- ROM: `cpu_timing_v25.z64`（NTSC、8 MB 必須、192 KiB）。結果: SD の `rdp_timing/cpu_timing_v25_NNN.txt`。
- タイトル → 黒い画面（十数秒）→ 青いバー（保存失敗は黄）。ケースごとに保存します。

## 比較
`python3 compare.py cpu_timing_v25_001.txt`（`ares_reference.txt` = パッチ 0044 のモデル）

## 出典
- 自前の測定（`bar_tasklog6.srm` / `bar_tasklog6_idle.srm`、`cpu_timing_v24_001.txt`）。ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon
