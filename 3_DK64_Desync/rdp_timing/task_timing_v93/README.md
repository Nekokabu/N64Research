# task_timing v93

作成: Nekokabu <nekokabu@gmail.com>

## 目的
SP DMA 転送 1 回が RDP を遅らせる量を、RDP が何を描いているかごとに測る。

task_timing v92 とパッチ 0070・0071 で、ゲームの VI に固有の差はなくなった。残っているのは次の 2 つである。
- 実タスクの横の RDP と RDP 単独の差が、場面 2 のリスト（h2172 / h2414 / h2695）でモデルが 0.2〜0.6% 多い（VI オフでも）。
- task_timing v91 で、bar_h2414 だけ転送 1 回あたりの損失がモデルで 4〜10% 多い。

モデルでは、転送の損失は RDP が描いているものに依らない。実機で依るかを確かめる。

## 内容
RDP 単独（完成済みのリスト）、CPU の負荷なし。リストから 1 種類の描画だけを残し、そのままの行と、タスク自身の SP DMA 転送を横で再生する行（`_r`、間隔 1 倍）を測る。

| 行の接尾辞 | 残すもの |
|---|---|
| `_full` | すべて |
| `_nodraw` | 三角形も矩形もなし（設定、ロード、先頭の消去） |
| `_a` / `_b` / `_c` / `_x` | 1 つのモードの三角形（a = IMAGE_READ + Z_UPDATE、b = IMAGE_READ のみ、c = Z_UPDATE のみ、x = 深度比較なし） |
| `_rect` | 矩形（テクスチャ矩形と塗りつぶし） |

`q_off` = VI オフ、`q_game` = ゲームの VI + AI。28 行 × 4 リスト × 2 回 = 224 回。R 行: DP 割り込みまでに再生が始めた転送の数。

その種類を描いているあいだの損失 =（行の損失 × 行の時間 − `_nodraw` の損失 × `_nodraw` の時間）÷（行の時間 − `_nodraw` の時間）。

## モデルの予測（パッチ 0071）
`ares_reference.txt`、`tools/tt93kinds.py`。モデルでは種類による差は小さい（bar_h2414、VI オフ: 全体 40.9、描画なし 42.0、モード x を描いているあいだ 37.1 クロック）。

## 使い方
- ROM: `task_timing_v93.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v93_NNN.txt`（小さい）。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0071 + ハーネス 9999、`ARES_PREFETCH=1` での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v86、v88、v91、v92）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
