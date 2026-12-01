# task_timing v62

作成: Nekokabu <nekokabu@gmail.com>

## 目的
v59〜v61 の続き。RDP が処理中のコマンドの種類ごとに、次の 2 つが RDP から奪う時間を測る。

1. CPU のデータキャッシュの**ライトバック**（書き込んだラインがキャッシュから出る時の 16 バイトの書き戻し）
2. **RSP の DMA**（RDRAM からの読み出し）

v59〜v61 で、キャッシュの充填はテクスチャのロード・Sync・状態コマンドの間は RDP をほとんど遅らせないことが分かった（パッチ 0051〜0053）。残りの CPU / RSP のメモリアクセスも同じかを確認する。

## 内容
v60 と同じ ROM（ビートルアドベンチャーレーシング (J) の 3 本、RDP 単独、DPC_CURRENT だけを読む密なループ）。

| 行 | VI | 1 周あたり |
|---|---|---|
| `off_tight` | なし | なし |
| `off_tight_wb1` | なし | データの充填 1 回（ライン順）+ そのラインへの書き込み。512 回後にライトバックで出るので、1 周にライトバック 1 回と充填 1 回 |
| `off_tight_seq1` | なし | データの充填 1 回（v60 と同じ。充填だけの基準） |
| `game_tight` | あり | なし |
| `game_tight_wb1` | あり | `off_tight_wb1` と同じ |
| `game_tight_dma` | あり | RSP がメガバイト 4 から 64 バイトを DMA で読み続ける（間に 300 回の空ループ。v55 の `_dma4` と同じ） |

各 2 回。`game_tight_dma` は最後に置いた（v55 でこれより速い DMA のループが実機で止まったため。この行で止まっても他の行の結果は残る）。モデル（パッチ 0001〜0053）では `bar_g3395` で 1 周あたりの損失は充填 + ライトバック 10.1 tick、充填だけ 3.9 tick、DMA の行は RDP の時間 +2.1%。

## 使い方
- ROM: `task_timing_v62.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v62_NNN.txt`（300 KB 前後の見込み）。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0053 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v55 / v59 / v60 / v61）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
