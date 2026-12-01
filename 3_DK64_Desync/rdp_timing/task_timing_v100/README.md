# task_timing v100

作成: Nekokabu <nekokabu@gmail.com>

## 目的
MGC 2011 デモの VI のモードで、CPU のキャッシュライン転送の待ちと、転送 1 回が RDP を遅らせる量を測る。

MGC のロガーのログを実機とモデルでフレームごとに比べると（`tools/mgc_parts.py`）、モデルはパート 3 の前半で 1.3%、パート 5 で 1.0% 長く、ほかのパートは −0.8〜0.0% である。RSP の時間はどこでも合っている。同じパートのリストを RDP 単独・VI オフで再生した以前の測定（rdp_timing v75）は、今のモデルで −0.4% / +0.2% で合う。差はリストの外、デモの中で RDP の横にあるものから来ている。

このデモの VI は 640×480 インターレース、AA モード 2（VI_CTRL 0x3242、VI_WIDTH 1280、X_SCALE 0x400）で、BAR と DK64（AA モード 0）とは違う。CPU の待ち（パッチ 0075）と転送 1 回の損失は AA モード 0 でしか測っていない。

## 内容
task_timing v96 と同じ ROM で、「ゲームの VI」の行だけ MGC の VI のモードで動かす。リストは BAR の `bar_s1716`（Z つきのテクスチャ三角形）と `bar_h2414`（書き込みだけの三角形）。毎周、空ループ 0〜15 周（`_j15`）または 0〜63 周（`_j63`）の間隔を置く。

| 行 | 内容 |
|---|---|
| `q_off_j15`、`q_off_j63` … | VI オフ、RDP 単独（v96 と同じ条件。同じ日の基準になる） |
| `q_game_j15`、`q_game_j63` … | **MGC の VI のモード** + AI、RDP 単独 |
| `_nodraw` | 三角形と矩形を No_Op にしたリスト |
| `q_task_j63` … | 実タスク（VI は MGC のモード） |

それぞれ負荷なしと `_d16`（データ充填・同じ行）、`_d4112`（別の行）、`_i32`（命令充填）、`_s16`（ストア）。45 行 × 2 リスト × 2 回 = 180 回（v96 と同じ長さ）。

v96 と違う点:
- ダンプの `.meta` の `vi0` / `vi2` / `vi12` を 0x3242 / 0x500 / 0x400 にした。プログラムは版数のほかは v96 と同じ（コードを足すとデータの配置がずれ、命令充填のループの素の時間が変わるため）。
- V_SYNC と V_VIDEO は本体の既定値のまま（0x20D、0x230203）。デモは 0x20C、0x2301FD で、絵の行が半ライン 3 本ぶん少ない。VI がバスを使う時間の差は 1% ほどで、測る量には響かない。
- VI の原点はテスト自身の画面のまま（デモは 0x600500）。
- **VI が動いているかの確認（プローブ）は BAR のモード用の基準（VI オフより 2% 以上遅い）のまま**。このモードでは VI の影響が小さく、基準に届かないことがある。その場合、結果に `NOT RUNNING - the VI rows below are invalid` と出るが、測定はそのまま進む。`# VI switch-on attempt N: probe …` の値で判断するので、そのまま送ってほしい。

## モデルの予測（パッチ 0077）
`ares_reference.txt` を参照。モデルは AA モード 2 の絵の区間で、CPU の待ちを以前の一律の値（データ 4、命令 6 サイクル）にしている。実機がこれと違えば、そこが MGC の差の候補になる。集計は `python3 tools/tt96cpu.py <結果> ares_reference.txt`、`python3 tools/tt96sum.py …`。

## 使い方
- ROM: `task_timing_v100.z64`（NTSC、8 MB 必須）。結果: SD の `rdp_timing/task_timing_v100_NNN.txt`（小さい）。途中で止まっても、そこまでの結果は SD に残る。
- 画面: 条件が 1 つ終わるごとに緑のバー、終了で青、タイムアウトで赤。VI のモードが変わる間、画面が乱れたり映らなくなったりすることがある。
- 参照: `ares_reference.txt`（ares + パッチ 0001〜0077 + ハーネス 9999 での同じ ROM の結果）。

## 出典
- 自前の測定（task_timing v94〜v99、rdp_timing v75、MGC / BAR のロガーのログ）。ゲームのメモリイメージは ROM に含まれますが、ソースの zip には入れていません。
- ares: https://github.com/ares-emulator/ares （ISC）。libdragon: https://github.com/DragonMinded/libdragon （Unlicense）。
