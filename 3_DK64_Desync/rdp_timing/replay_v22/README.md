# ハーネスでの再生結果（series v22）

- `task_timing_v24_v22.txt`: task_timing v24 を series v22 のハーネスで走らせた結果（= `../task_timing_v24/ares_reference.txt`）。v23 と同じ条件（idle / chase / +bigfifo / +bigfifo+frozen / +replay / +replay_neutral / +replay_skip / +rsp_spin）を含むので、
  `../task_timing_v24/compare.py ../../hw/task_timing_v23_ntsc_002.txt task_timing_v24_v22.txt` で v23 の実機結果と並べられます（series v21 は `../replay_v21/task_timing_v23_v21.txt`）。
- ゲームのタスクログは `mgc_tasklog/ares_v22_*`、`dk64_tasklog/ares_v22*`、`bar_tasklog/ares_v22*`。
- 再生リスト（VI オフ、RSP 停止）と rdp_timing v52〜v57 の CPU 起動の測定（RSP 停止）は 0027 の影響を受けないので走らせ直していません（RSP を動かす v41 / v53 / v54 の供給系列は影響を受けますが、未再実行です）。
- `v58_v22.txt`: rdp_timing v58 を series v22 のハーネスで走らせた結果（`T_ZPASS=0.9`。= `../v58/ares_reference.txt` の元）。
- BAR intro の項別の実行は `bar_tasklog/variants_v22/`。
- `v59_v22.txt`: rdp_timing v59 を series v22 のハーネスで走らせた結果（`T_ZPASS=0.9`）。
- `cpumib_bar_v22.txt` / `cpumib_dk_v22.txt` / `cpumib_mgc_v22.txt`: `ARES_CPU_MIB=1` の出力（RDP が動いている間の CPU のキャッシュ充填を、対象の 1 MiB の種類と番号で計数。BAR intro 2600 VI、DK64 6000 VI、MGC ログ a 2500 VI）。
  このノブは作業ツリーのハーネスにだけあります（9999 = series v22 には未収録。次の series で入れます）。

作: Nekokabu <nekokabu@gmail.com>
