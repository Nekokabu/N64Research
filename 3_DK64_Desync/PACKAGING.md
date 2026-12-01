# 配布物の区分 / Packaging

作成: Nekokabu <nekokabu@gmail.com>

| zip | 用途 | 内容 |
|---|---|---|
| `ares_rdp_timing_vNN.zip` | 手元での検証の再現（作業用。再配布しない） | このフォルダの全部（ROM、ゲームのメモリイメージ、録画は含まない） |
| `ares_rdp_timing_vNN_public.zip` | 公開・再配布用 | 作業用から下の表のファイルを除いたもの |

公開用から除くファイル（市販ゲーム・デモを動かして得た派生データ、録画の派生データ）:

| ファイル | 内容 | 作り直し方 |
|---|---|---|
| `rdp_timing/task_timing_v22`〜`v44`、`v91` の `dmas/*.dmas` | タスクの SP DMA 転送の表（アドレス、長さ、向き、待ち） | 同じフォルダの `make_dmas.py` / `make_dmas91.py`（`tools/README.md` の該当項目） |
| `rdp_timing/v75/units.txt` | 再生リストの単位の位置と先頭のコマンド語 | 自分のリストのダンプから（`tools/README.md` の v75 の項目） |
| `rdp_timing/task_timing_v46`〜`v49` の `segs.h`、`segs.txt`、`segs_v47.txt` | リストを切る位置の表 | 同じフォルダの `make_segs.py` |
| `rdp_timing/replay_v32/compare_v48_all.txt`、`compare_v49_all.txt` | 単位ごとの比較（先頭のコマンド語を含む） | 各 ROM の `compare.py -v` |
| `*.npz` | 録画から出したフレームごとの数値列 | 自分の録画から（`tools/README.md`） |

公開用にも入れるもの（2026-12-01 決定）: 自作ロガーの `*.srm`（SRAM に書いたフレーム時刻の表。83 個とも先頭がロガーの識別子 `BARL` / `DKTL` / `MGTL` で、ゲームのセーブデータは含まない）と、`*_tasklog/` の `hook*.bin`（自作ロガーのコードをアセンブルしたもの）。

両方の zip に共通して含めないもの: `*.z64`、`*.n64`、`filesystem/`（ゲームのメモリイメージ）、`build/`、`*.npy`、録画。

English: the `_public` zip is the one to redistribute. It leaves out the files above: data derived from running commercial games / demos or from a video recording. The logger's own tables (`*.srm`) and its assembled code (`hook*.bin`) are in both zips. Each can be made again with the script named in the right column. Neither zip holds ROMs, memory images of games or recordings.
