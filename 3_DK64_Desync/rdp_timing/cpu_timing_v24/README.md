# cpu_timing v24

作成: Nekokabu <nekokabu@gmail.com> ／ 2026-11-23

キャッシュ全体を回る cache 命令のループ（`osWritebackDCacheAll` とその仲間）の所要を測る。RCP は停止、VI_CTRL = 0。

## 背景
BAR の「オーディオタスク終了 → グラフィックタスクの読み込み」は、モデルが実機より約 5%（約 700 サイクル）長い。モデルでこの区間（約 14900 サイクル、実行命令は 2976 個だけ）を追うと、

| 部分 | サイクル |
|---|---|
| ロガー自身（SP 割り込みの記録） | 860 |
| 例外ハンドラの残り → スレッドの切り替え開始 | 900 |
| スケジューラスレッドのコンテキスト復帰（データ充填 27、書き戻し 24） | 1610 |
| スケジューラの処理 | 4950 |
| **`osWritebackDCacheAll`（`cache 0x01` を 512 回。汚れたライン 128 本を書き戻す）** | **6480（43%）** |

ゲームは `osSpTaskLoad` のたびにこのループを通る。v20 / v22 で測ったのは Hit_Write_Back_D と Hit_Invalidate_I を 1 個ずつで、インデックス指定の命令と、書き戻しが続く形は未測定。1 周 1 サイクルの違いで 512 サイクルになる。

## 測定（W 行、20 ケース × 3 回）
ゲームと同じループ `cache op, 0(t0); sltu at, t0, t1; bnez at; addiu t0, t0, 16` を 512 周、COP0 Count で計時。
- Index_Write_Back_Invalidate_D（0x01）: 全ライン無効 / 有効できれい / 全部汚れ（8 KiB 連続、または 1 本ごとに別の 2 KiB の行）/ 4 本に 1 本汚れ（残りはきれい・無効）/ 8 本に 1 本。
- Hit_Write_Back_D（0x19）、Hit_Write_Back_Invalidate_D（0x15）、Hit_Invalidate_D（0x11）: ミス / きれい / 汚れ。
- 命令キャッシュ: Index_Invalidate_I（0x00）全体、Hit_Invalidate_I（0x10）ミス。

モデルの値（nop に置き換えたループを超える 1 周あたりのサイクル）: きれい・無効 4.0、全部汚れ 14.1（連続）/ 24.5（別の行）、4 本に 1 本 6.6 / 9.1、命令キャッシュ 5.0〜5.1。

## 実行
- ROM: `cpu_timing_v24.z64`（NTSC、8 MB 必須、192 KiB）。結果: SD の `rdp_timing/cpu_timing_v24_NNN.txt`。
- タイトル → 黒い画面（十数秒）→ 青いバー（保存失敗は黄）。ケースごとに保存するので、途中で止まっても結果が残ります。

## 比較
`python3 compare.py cpu_timing_v24_001.txt`（`ares_reference.txt` = パッチ 0043 のモデル）

## 出典
- 自前の測定（`bar_tasklog` hw_005 / hw_006、`cpu_timing_v20〜v23`）。ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon
