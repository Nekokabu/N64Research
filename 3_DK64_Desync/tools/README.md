# tools — 検証環境の作り直し手順（2026-11-11 に作業環境が失われたため同梱）

1. ares: `git clone https://github.com/ares-emulator/ares && git checkout a774671d`、`git am ../0001-*.patch … 0019-*.patch`、`git apply ../9999-*.patch`、
   `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DARES_CORES=n64 && ninja -C build headless`。
2. ノブ: `knobs_v6.txt` の内容 + `T_CPUX=10.4 T_CPUXI=5.8 T_CPUXW=5 T_CPUXU=2.6 T_VIXS=2.4 T_DMAXB=9 T_DMAVIX=1`（series v16 のコアの値。series v15 までは `T_CPUX=10 T_CPUXI=8.5 T_CPUXW=1`、`T_CPUXU=4`） を環境変数に置く（`run_set.sh` が行う）。
   series v14 の既定はハーネスに入っているので、追加の指定は不要（`T_CLIPMODEL=0 T_ZCBMODEL=0 T_TRIFLOOR=0 T_WOTRI=5 T_WOSHADE=7 T_WOTEX=30 T_BLSP=0 T_BLSPW=0 T_ZSP=0` で series v13）。
3. ゲームの ROM（同梱していません）から常駐ロガー入りの ROM を作る: `mgc_tasklog/make_patch.py`（+ `v2/` の a / b / c）、`dk64_tasklog/make_patch.py`、`bar_tasklog/make_patch.py`。
4. `run_set.sh OUTDIR [ノブ…]`: MGC の 4 本・DK64・BAR をハーネスで走らせ、RAM からログを取り出す。BAR はコントローラパックの確認画面を
   `bar_input.txt`（フレーム 700 で A、900 で下、950 で A）で抜ける。
5. 比較: `mgc_tasklog/parts.py`（MGC のパート別）、`games.py OUTDIR`（DK64 のフレームデルタの分布、BAR intro のセグメント別フレーム数 — 実機のタスクログとの比較）。
6. テスト ROM: libdragon（preview ブランチ）+ 公式のビルド済みツールチェーン（`gcc-toolchain-mips64-x86_64.deb`）で `rdp_timing/vNN` を `make`。
   v22〜v42・v46 はゲームのリスト（`filesystem/*.bin`、同梱していません）が要る。

7. 再生 ROM（v29 / v38 / v42 / v46 / v51）のリスト: `lists.sh OUTDIR` でハーネスから取り直せます（各 ROM の `filesystem/` に置いて `make`）。
   `runrom.sh BIN ROMDIR ROM OUT [ノブ…]` がテスト ROM をハーネスで走らせて結果を取り出し、`cmp.py 実機ファイル full,tri_only run1.txt …` が再生リストの実機との比を出します。
8. `evalall.sh TAG BIN [ノブ…]`: v29 / v38 / v46 / v51 をまとめて走らせ、`evalsum.py` が実機との差（定常状態）を出します。`v50cmp.py` / `zmix2.py` は v50 用、
   `trih.py` は SYNC ログの `TRIH` 行（三角形の種類別の集計）とかたまりの残差の回帰。これらのスクリプトの入出力の場所は `/home/claude/out/rb_runs` 前提です（適宜書き換えてください）。
9. series v15 のハーネスのノブ: `T_M15=0 T_BLSP=12 T_WIDENMIN=0 T_FILLSP=0 T_FILLSPW=0 T_FILLPX=0` で series v14 の挙動。`T_ROWABOVE`（シザーの上の行、既定 9.16）、
   `T_ZSPW`（640 幅の Z 付きスパンの割引、既定 5）、`T_ZWIDE`（16 px 超の Z 付きスパンの部分不通過、既定 1）、`T_CVG`（被覆 0 の行を空行扱いにする実験、既定 0 = 不採用）、
   `T_CLIPYA` / `T_CLIPYB`（上 / 下の行の加算、既定 0）。`T_ZPASS=1 / 0` で Z 通過率を固定。

旧来の「DK64 スコア」と BAR のクラッシュ場面（録画のシルエット比較）のスクリプトは失われたため、以後は実機タスクログとの直接比較（`games.py`）に置き換えています。

作: Nekokabu <nekokabu@gmail.com>
10. series v16 のハーネスのノブ: `T_CLKFIX=0`（DPC_CLOCK の端数を捨てる = series v15 までのレジスタ）、`T_CLKSCALE`（リスト単価の較正、既定 0.9828。1 で series v15）、
    `T_CLKSCALED=1`（他のバスマスタへの損失にも較正を掛ける）、`T_DMAWLAT`（RDRAM への書き込み DMA の所要の差、既定 −28 システムクロック）、
    `T_DMAMODEL=1`（SP DMA の損失を v52 の値に: 読み 3.5 + 1.11 clk / 8 B、書き 2.4 + 1.07、間隔が倍になるごとに +0.55 / +0.3。既定 0 = 9 + 1.2 clk / 8 B）。
    series v15 の挙動 = `T_CLKFIX=0 T_CLKSCALE=1 T_DMAWLAT=0 T_CPUX=10 T_CPUXI=8.5 T_CPUXW=1 T_CPUXU=4`。
    `ARES_IMG_LOG=1` はカラー / Z バッファの設定ごとにアドレスとコマンドバッファの現在位置（`cur=`）、リスト番号、時刻を出します。
11. `v52cmp.py 実機 run…`（R / S0 / S）、`clkratio.py ファイル…`（DPC_CLOCK ÷ CPU カウント）、`v42cmp.py 実機 run…`（CPU / SP DMA の負荷 1 回あたりの RDP の損失）、
    `v41cmp.py ファイル…`（RSP 供給の 1 塊あたりの損失と、v52 の値を引いた残り）、`../mgc_tasklog/buffers.py ares.srm`（カラーバッファ別のフレーム時間、実機と ares）。
12. series v17 のハーネスのノブ: `T_PLACE=0`（0022 の場所の加算を切る = series v16）、`T_DMAMODEL=1`（SP DMA の損失を v52 / v53 の実測値に。既定 0 = コアと同じ 9 + 1.2 clk / 8 B）、
    `T_VICLASS=2`（VI が描画先と同じ 1 MiB を表示しているときの係数、v45。保留中）。`ARES_IMG_LOG=1` は VI_ORIGIN（`vi=`）と VI_ORIGIN への書き込み（`VIORG`）も出します。
13. `v53cmp.py 実機 run…`: v53 の P / F / Q / V を実機と並べます（F は 1 KiB の塊 1 つあたり）。
14. series v18 のハーネスのノブ（既定はコアと同じ）: `T_DMAMODEL=0`（SP DMA の損失を 9 + 1.2 clk / 8 B に戻す = series v17。このとき `T_DMAXB=9` が効く）、
    `T_AI=0`（AI の損失を切る）、`T_VIWAA2=0`（AA モード 2 の VI 係数をスパンとロードだけに）。series v17 の挙動 = `T_DMAMODEL=0 T_AI=0 T_VIWAA2=0`。
    `ARES_IMG_LOG=1` は AI_LEN への書き込み（`AILEN` アドレス、長さ、レート）も出します。
15. テスト ROM を作るときの決まり: 結果ファイル名（`sd:/rdp_timing/<名前>_v<版>_NNN.txt`）、タイトル、ヘッダ行の版は、ソースの `VERSION` 定義 1 か所から作る
    （rdp_timing v43〜v54 は元にした版の名前を書いたままで、v52〜v54 が `rdp_timing_v42_NNN.txt`、v50 が `v40`、v51 が `v38` で保存されていた）。
    README に書くファイル名は、ROM 内の文字列（`strings ROM | grep _v`）で確かめてから書く。
16. `bar_tasklog/seg0.py 実機_frames.txt ares_frames.txt`: BAR intro の最初の場面をフレーム番号で突き合わせ（RSP 完了、RSP 完了 → DP 完了、周期）。
    ハーネスの `ARES_TASK_LOG=1` は `TASKPROF`（タスクごとの RSP 稼働時間・DMA 回数 / バイト数 / 所要・DPC レジスタの読み書き回数）と `TASKDPC`（レジスタ別の累計）も出します。
    `ARES_DUMP_TASK=N[,N…]:dir` は複数のグラフィックタスクを dir/N/ に書き出します（task_timing v21 のダンプ）。
17. series v19 のハーネスのノブ: `T_STARTV=0`（START_VALID を次の DP_END 書き込みで落とす = series v18）。
    `tt21cmp.py 実機 run…`: task_timing v21 の RSP 完了 / DP 完了、RSP 単独、RDP 単独、RSP が横で動く分、RSP の最大先行バイト数を実機と並べます。
18. rdp_timing v55 / v56（`rdp_timing/v55`、`rdp_timing/v56`）: `compare.py 実機.txt ares.txt` で SP DMA / CPU 負荷 1 回あたりの RDP の損失を並べます。
    v55 の BAR / DK64 の「game」行は VI が起動しないまま測っていたため無効（VI_CTRL の後に VI_ORIGIN を書いていなかった）。
    v56 は VI の起動を CPU 側のプローブで確かめ、各行の最後の列に起動までの試行回数を出します（0 = 起動を確認できず、その行は無効）。
    ares 側の出力は `rdp_timing/replay_v19/v55_v19.txt`、`v56_v19.txt`（`T_ZPASS=0.9`）。
19. series v20 のハーネスのノブ: `T_VIXK=0`（競合の VI 倍率を種類によらず 1 つの係数 `T_VIXS` に戻す = series v19）、
    `T_VIXD` / `T_VIXD2`（SP DMA、AA 0/1 と AA 2/3）、`T_VIXC` / `T_VIXC2`（CPU のデータ）、`T_VIXI` / `T_VIXI2`（CPU の命令充填）。
    `rdp_timing/v57/compare.py 実機.txt ares.txt`: v57（SP DMA の場所と連続転送、VI オン）。ares 側の出力は `rdp_timing/replay_v20/`（`v56_v20.txt`、`v57_v20.txt`、`T_ZPASS=0.9`）。
    `mgc_tasklog/parts.py TAG a_frames b_frames main_frames`（3 番目は `ares_main_frames.txt`）。
20. series v21 のハーネスのノブ: `T_DMAPLACE=0`（SP DMA の場所の加算を切る = series v20）、`T_DMACOL` / `T_DMADEP`（カラー / Z バッファと同じ 1 MiB の加算）。
    `ARES_DMA_MIB=1`: RDP が動いている間の SP DMA を、対象の 1 MiB の種類（リスト / カラー / Z / VI 表示中）と番号で数え、終了時に `DMAMIB` / `DMAMIBN` 行で出します。
    `ARES_DMA_LOG=1`: すべての SP DMA を `DMALOG アドレス 長さレジスタ 書き込み 前の転送の終了からの RDP clk RDP 凍結 SP 側アドレス` で出します。
    task_timing v22 の表は、task_timing v21 を `ARES_TASK_LOG=1 ARES_DMA_LOG=1` で走らせた標準エラー出力から `rdp_timing/task_timing_v22/make_dmas.py ログ 出力先 15 3` で作ります
    （15 = 再現マイクロコードで前の転送の終了から次の開始までにかかる RSP サイクル、3 = 遅延ループ 1 回のサイクル。ハーネスの `DMALOG` で較正）。
    `rdp_timing/task_timing_v22/compare.py 実機.txt ares.txt`: 実タスクの損失と、再現した転送の損失を並べます。
21. series v22 のハーネスのノブ: `T_RSPRUN`（既定 0.0082 = コアと同じ。RSP が動いている間に RDP が失う割合。`T_RSPRUN=0` で series v21）、`T_RSPRUNVI`（既定 6.4。VI 係数の超過に掛ける倍率）。
    `rdp_timing/task_timing_v24/compare.py 実機.txt ares.txt`: task_timing v22 / v23 / v24 の集計（VI を確認できなかった条件は「VI NOT RUNNING」と表示）。
    v24 の表は `make_dmas.py ログ 出力先 19 3`（マイクロコードの分岐が増えたので 15 → 19）。
22. `bar_tasklog/variants_v22/`: BAR intro を、ハーネスの項を 1 つずつ切って走らせたタスクログ（どの項がゲーム中の「タスク開始 → RSP 完了」をどれだけ延ばしているか）。
    BAR だけを走らせるには `run_set.sh` の BAR の行と同じコマンド（4000 フレーム、`--dumpram ram_bar@3999`、RAM の 0x710000 から 32 KiB がログ）を使います。
    `rdp_timing/v58/compare.py 実機.txt ares.txt`: v58（合成三角形の横での CPU 負荷）。ares 側の出力は `rdp_timing/replay_v22/v58_v22.txt`。
23. `ARES_CPU_MIB=1`（作業ツリーのハーネスのみ、9999 には未収録）: RDP が動いている間の CPU のデータ / 命令キャッシュ充填を、対象の 1 MiB の種類（リスト / カラー / Z / VI 表示中）と番号で数え、終了時に `CPUMIB` / `CPUMIBN` 行で出します。
    `rdp_timing/v59/compare.py 実機.txt ares.txt`: v59（負荷の場所ごとの CPU 競合）。ares 側の出力は `rdp_timing/replay_v22/v59_v22.txt`。
24. series v23 のハーネスのノブ: 基本のノブ列は `T_CPUX=9.95 T_CPUXI=6.1 T_CPUXW=5 T_CPUXU=2.6 …`（`run_set.sh` / `runrom.sh` / `lists.sh` を更新済み。上の項目に残る `T_CPUX=10.4 T_CPUXI=5.8` は series v22 までの値）。
    `T_CPUPLACE=0 T_CPUX=10.4 T_CPUXI=5.8` で series v22（CPU 転送の場所の加算なし、命令充填だけの VI 倍率あり）。
    `ARES_CPU_MIB=1` は series v23 の 9999 に入りました。`rdp_timing/v60/compare.py 実機.txt ares.txt`: v60（合成三角形の横での CPU 負荷、場所の効果なし）。
25. `rdp_timing/v61/compare.py 実機.txt ares.txt`: v61（ゲームのリスト 29 本の横での CPU 負荷）。リストごとの損失、実機 ÷ ares、実機の DPC カウンタ、`list_stats.txt`（ハーネスが数えたリストの中身）を並べます。
    v61 のリストは `ARES_DUMP_LISTS=first:last:dir` を範囲指定で使って書き出しました（BAR `1715:2300`、3200 フレーム、入力スクリプトつき / DK64 `6300:6460`、14600 フレーム / MGC `4050:5815`、10700 フレームと `152:152`）。
    series v23 のハーネスでは DK64 の同じ番号のリストが v14 のときと少し違う大きさになります（6372 番のファイル: 407760 → 408240 B）。`dk64_d6373` は以前のファイルのままです。
    `T_CPUSHARE=1`（作業ツリーのハーネスのみ、9999 には未収録。`rdp_timing/replay_v23/share_trial.diff`）: v60 から作った式の試行。不採用。
26. `rdp_timing/v62/compare.py 実機.txt ares.txt`: v62（ゲームのリストの 1 ビットを変えた版と合成三角形の横での CPU 負荷）。まばらな 3 つの頻度の傾きから 1 回あたりの損失を出し、元のリストに対する比を並べます。
    `tools/v61_analysis/`: v61 の解析（リストごとの時間の内訳と損失の回帰。`README.md` 参照）。
    `T_CPUMODE=1`（作業ツリーのハーネスのみ、9999 には未収録。`rdp_timing/replay_v23/harness_worktree.diff`）: v61 の回帰の試行。採用は保留。項目 25 の `share_trial.diff` はこの差分に含めました。
27. `rdp_timing/v63/compare.py 実機.txt ares.txt`: v63（1 種類の仕事だけのリストと、ゲームのリストのロードなし版の横での CPU 負荷）。
    `T_CPUACT=1 T_CPUX=8.45 T_CPUXI=4.8`（作業ツリーのハーネスのみ、9999 には未収録）: テクスチャロード中 4.2 / 4.0 clk、塗りつぶし中 22 clk、それ以外は基本値、を前フレームの時間配分で重み付けする試行。採用は保留（v63 の結果待ち）。
    `tools/v61_analysis/joint.py`、`fit4.py`: v61 + v62 の 53 本の回帰。
28. `rdp_timing/v64/compare.py 実機.txt ares.txt`: v64（64 画素より広いスパンほかの横での CPU 負荷）。
    `tools/v61_analysis/activity.py`: 直接測った仕事ごとの損失（v60 / v63）を、リストの時間配分（`v61_feat.txt` / `v62_feat.txt` / `v63_feat.txt`）で重み付けして、v61〜v63 の 66 本の損失を予測する（当てはめなし。REPORT 追記 15 の表）。
29. `rdp_timing/v65/compare.py 実機.txt ares.txt`: v65（Z テストを通過するスパンと、Z バッファを最遠 / 最近にしたゲームのリストの横での CPU 負荷）。
    `tools/v61_analysis/activity.py` の表は「幅が広いほど小さい」値（v60 / v63）のままです。v64 で、その下がり方は Z の不通過によると分かったので、v65 の結果で「通過 / 不通過」の表に作り直します。
30. `rdp_timing/v66/compare.py 実機.txt ares.txt`: v66（ゲームのリストを 元のまま / Z 比較オフ / Z バッファ最近 で比べる）。最後の表が「元のリストが、何も書かない〜全部書くのどこにあるか」。
    `tools/v61_analysis/activity2.py [v]`: 通過 / 不通過で作り直した損失の表（v60 / v63 / v64 / v65 の直接の値）による予測。`v61〜v65_zauto_feat.txt` は、各 ROM を `T_ZPASS` を付けずに（ares 自身の通過率の推定で）走らせたときの `FEAT` / `FMODE` 行。
31. `rdp_timing/v67/compare.py 実機.txt ares.txt`: v67（ゲームのリストから Z を使わない描画 / Z を使う描画を抜いた版の横での CPU 負荷）。
    v62 と v66 は実機で `bar_s2120` の直後の `bar_2316 full` で止まった（原因未特定、ares では完走）。v67 は `bar_2316` を最初に測り、リストの読み込み直後にも保存する。
32. `rdp_timing/v68/compare.py 実機.txt ares.txt`: v68（v67 の残りのリスト）。
    テスト ROM の注意: **VI をオフにしたまま（`set_vi(0)` の後）割り込みを有効にしない**。保存や画面表示の前に必ず `vi_console()` を呼ぶ（v67 までの `rdp_recover()` はこれを欠いていて、RDP がタイムアウトすると記録を残す前に落ちていた。v68 で修正）。
33. `rdp_timing/v69/compare.py 実機.txt ares.txt`: v69（実機で止まった並びの再現）。
    `T_CPUACT=2`（作業ツリーのハーネスのみ、9999 には未収録）: 仕事ごとの損失の表（`timingSpan` 内の表、ロード 4.2 / 4.0、その他 4.6 / 4.4、通過率 1 / 重ね描き）を前フレームの時間配分で重み付けして CPU 転送の基本値にする。
    `tools/v61_analysis/activity2.py` が同じ表でリストごとの予測を出す（追記 20 の表）。ゲームの結果は `run_set.sh OUT T_CPUACT=2`。
34. `rdp_timing/v70/compare.py 実機.txt ares.txt`: v70（診断用: 実機で止まるコマンドの特定）。K 行の比較のあとに、実機ファイルがどこで終わっているか（`KD` 行）を表示する。
    series v24 の確認: `HEADLESS=<v24 のハーネス> tools/run_set.sh OUT` → `tools/games.py OUT`、`mgc_tasklog/parts.py`（`rdp_timing/replay_v24/games_v24.txt`）。
    `tools/v61_analysis/scenes.py 実機v61 ares_a ares_b…`: v61 の損失を場面ごとに（追記 21 の表）。`tools/v61_analysis/pipebusy.py 実機v61`: 実機の損失を DPC_CLOCK / DPC_PIPEBUSY から読み比べる。
    ハーネスのノブ `T_CPUACT=0`: パッチ 0029 を切る（series v23 と同じ値）。`ARES_FEAT_LOG=1`（リストごとの時間の内訳）は 9999 に入りました。
    テスト ROM の注意: **負荷つきの測定を DPC_CLOCK で読まない**（負荷のループが DP 割り込みを見るまでの遅れが入る）。DPC_PIPEBUSY を記録して、そこから損失を出す。
35. `rdp_timing/v71/compare.py 実機.txt ares.txt`: v71（T = Sync_Full の後ろの語を RDP がどう扱うか、K = 止まった並びの取り直し）。`tools/v61_analysis/tail.py`（`LISTS=<filesystem のディレクトリ>`）: v70 までの配置での各リストの長さ・Sync_Full の位置・後ろの語数。
    `tail.py 旧リスト 新リスト`: 旧リストの尾部の位置に、新リストのどんな語があるか（コマンドとして読んだ場合）。
    テスト ROM の注意: **リストの Sync_Full の後ろにコマンド語を置かない**（RDP は 23〜29 語先まで読んで止まり、残りを次のリストの開始時に RDRAM から読んで実行する）。
36. `rdp_timing/v72/compare.py 実機.txt ares.txt`: v72（合成リストの系列 M / N / P を DPC_PIPEBUSY つきで再測定）。
37. `tools/v61_analysis/activity3.py [v | リスト名]`: 表を DPC_PIPEBUSY の値（v72）で読み直し、実機側も DPC_PIPEBUSY から読んだ損失と比べる（78 本）。リスト名を渡すと、そのリストの時間の内訳と種類ごとの損失を出す。
    `rdp_timing/v73/compare.py 実機.txt ares.txt`: v73（Z なしでカラーバッファとブレンドするスパン）。
38. series v25 の確認: `HEADLESS=<v25 のハーネス> tools/run_set.sh OUT` → `tools/games.py OUT`、`mgc_tasklog/parts.py`（`rdp_timing/replay_v25/games_v25.txt`）。
    `tools/v61_analysis/activity4.py`: パッチ 0030 の表（DPC_PIPEBUSY 読み + v73 の Z なしのブレンド）による 78 本の予測。通過の割合を 1 ÷ オーバードロー / 1 にした 2 通りを出す。
    `tools/v61_analysis/activity5.py`: v61 の 29 本で、連続の値の表と「64 画素超はまばらの値」の表を、実機の連続 / まばらの負荷と比べる。

39. series v26（パッチ 0031 / 0032）の確認:
    `rdp_timing/v74/compare.py 実機.txt ares.txt`: v74（CPU の転送の場所は 1 MiB 単位か RDRAM チップ単位か）。
    `rdp_timing/task_timing_v26/compare.py 実機.txt ares.txt`: task_timing v25 / v26（実タスクの再生で VI の表示先と AI を変える。v25 の実機ファイルは 27 条件目から VI が止まっていて無効）。
    `tools/tt26_blank.py hw/task_timing_v26_ntsc_001.txt`: 再生中の RDP の進み（TR 行）から、VI が画面の外にいる間（垂直帰線）の RDP の速さを VI オフの実行と比べる。
    `bar_tasklog/idle_cmp.py 実機通常 実機待機 ares通常 ares待機 [task_timing実機 task_timing ares]`: BAR intro の最初の場面をフレーム番号で突き合わせ、CPU 待機版の時間と「通常 − 待機」（= CPU の分）を実機 / ares で比べる。再生との対応も出す。
    `bar_tasklog/counters_cmp.py 実機待機v6 実機通常v5 task_timing_v26実機`: ロガー v5 が記録したゲーム中の DPC_BUFBUSY / DPC_TMEM を、同じタスクの再生の値と並べる。
    ロガー v5（`bar_tasklog/hook.S`）のビルド: `mips64-elf-gcc -c -x assembler-with-cpp -march=vr4300 -mabi=32 -G0 [-DIDLE_CPU] hook.S -o h.o`、
    `mips64-elf-ld -Ttext 0x80700000 -e _start h.o -o h.elf`、`mips64-elf-objcopy -O binary -j .text h.elf hook.bin`（旧版は `hook_v3.bin` / `hook_idle_v4b.bin`）。
    ハーネスのノブ: `T_VIPICM=0`（0031 を切る = VI の負荷を常時に。`T_VIPIC` は画面内の倍率、既定 1.16）、`T_AITASK=0`・`T_LOADVI=0`（0032 を切る）。3 つとも切ると series v25。
    ログ: `ARES_TEX_LOG=1`（`ARES_IMG_LOG=1` と併用。Set_Texture_Image のアドレスも IMG 行に出す）、`ARES_PI_LOG=1` に SI DMA の行（SIDMA）を追加。
40. series v27（パッチ 0033）の確認: `bar_tasklog/seg1_cmp.py 実機通常 実機待機 ares通常 ares待機`（BAR の次の場面をフレーム番号で突き合わせ）、
    `rdp_timing/task_timing_v27/compare.py 実機.txt ares.txt`（開始する走査線を変えた再生）。出力は `rdp_timing/replay_v27/`。
    ハーネスのノブ: `T_ZSHADOW=0`（影の Z バッファを使わず重なりからの推定に）、`T_ZAREAFRAME=1`（推定の面積を Sync_Full 時点のシザーに）。両方で series v26。`T_ZLOSSH=1` は試行用（CPU 損失の通過分を H(n)/n に）。
41. series v28（パッチ 0034 / 0035）の確認: `tools/tt29cmp.py 実機.txt ares.txt`（v29: 待ち方ごとの延び）、`rdp_timing/task_timing_v28〜v32/compare.py`、
    `bar_tasklog/idle_cmp.py 実機通常 実機待機 ares通常 ares待機`（ares のログは `bar_tasklog/ares_v28_frames.txt` / `ares_v28_idle_frames.txt` = 0034 時点）。出力は `rdp_timing/replay_v28/`・`replay_v29/`。
    ハーネスのノブ: `T_REGREAD=0`（レジスタ読み出しの損失なし）、`T_RSPRUN=0.0082`（0027 の項を戻す）、`T_CPUXR`（非キャッシュの RDRAM 読み出し）、`T_UCREADSTALL`、`T_MIREAD=22`（MI の読み出しを他と同じに）、
    `T_ISEQ=0`（0035 を切る）、`T_ROW=1`（v31 の行の規則: 1 MiB ごとに CPU が最後に使った 2 KiB の行なら安い）/ `2`（常に別の行）/ `3`（命令充填だけ行の規則）。`ARES_SYNC_LOG=1` の BYTES 行に mmiord / mmiowr（レジスタの読み書きの累計）。
    テスト ROM で RSP / RDP の終了を待つときは、SP / DP 割り込みを MI_MASK で通して Cause レジスタ（mfc0）で見る（レジスタを読むと RDP が止まる）。

42. series v29（パッチ 0036 / 0037）の確認: `rdp_timing/task_timing_v32〜v44/compare.py 実機.txt ares_reference.txt`（各 ROM の README 参照。v39〜v44 の ares 側は `ARES_INTERPRETER=1`、v39 はさらに `ARES_SP_PC_LIVE=1`）、
    `tools/tt39fit.py`（v39 の F 行を `ARES_END_LOG=1` の区間ごとの集計に回帰）、`tools/tt39dma.py`（v23 / v24 の再生行から転送 1 回の所要）、`tools/tt41fit.py`（v39 の F 行 − モデルを区間内の転送で整理）。出力は `rdp_timing/replay_v32/`（`compare_v32〜v44*.txt`、`fit_v39*.txt`、`games_v29.txt`、`games_0036.txt`）。
    ハーネスのノブ: `T_ROW=0 T_TASKX=0`（0036 を切る = ほぼ series v28）、`T_ROWP` / `T_ROWPVI` / `T_LINESIZE` / `T_SAMEROWCPU`。`T_DMA2=0`（SP DMA の所要を series v28 に）、`T_DMA2RF` / `WF`（固定分）、`T_DMA2RR` / `WR`（8 バイトあたり）、`T_DMA2ROW`、`T_DMA2CHAIN=0`、`T_DMAMEM1` / `2` / `3`（転送中のメモリステージの損失、系統クロック。0 0 0 で無効）、`T_DMAMEMDATA=0`（転送の先頭から適用）。
    ログ: `ARES_CPU_TRACE=dir:from-to`（グラフィックタスクごとの CPU のバス転送）、`ARES_END_LOG=1`（RSP が DP_END を書くたびの累計: busy、DMA、パイプライン、命令の種類）、`ARES_TASK_LOG=1` の TASKPROF / TASKPIPE / TASKDUAL / TASKOPW / TASKOPR / TASKOPA 行、`ARES_SYNC_LOG=1` の BYTES 行（same / other / wback2 / rest）。
    テスト ROM の決まり: 動作中の SP_PC は読んでも正しい値にならない。RSP の数サイクルの比較は ares をインタプリタで動かす（リコンパイラはブロック単位で時間を進める）。ゲームのマイクロコードは RDRAM のイメージ上で書き換えられる（v43）。
43. series v30（パッチ 0038）の確認: `rdp_timing/task_timing_v45/compare.py 実機.txt ares_reference.txt 実機の待機版フレーム表 ares の待機版フレーム表`、`rdp_timing/task_timing_v47/compare.py 実機.txt ares.txt [-v]`（片ごと。ares 側は `T_BUSYCNT=1`）、
    `rdp_timing/task_timing_v48/compare.py 実機.txt ares_reference.txt [v47 の実機.txt] [-v]`（コマンド 1 個ずつ）、`rdp_timing/task_timing_v49/compare.py`（実機結果待ち）。出力は `rdp_timing/replay_v32/`（`compare_v45.txt`、`compare_v47*.txt`、`compare_v48*.txt`、`v47_ares_0038.txt`、`games_v30.txt`）。
    解析: `tools/tt47tri.py cmdlog 全ワード segs.txt タスク 片`（片の三角形の一覧: 行数、シザー外の行・画素）、`tools/tt48edge.py`（parallel-rdp の `span_setup.comp` と同じ辺の計算。`rows_of(words, scissor)` が行ごとの有効・開始・終了・歩き始めを返す。「有効な行で lod < 0」が一周する行）、`tools/tt47feat.py`（片ごとの特徴への回帰）。
    ハーネス: `T_WRAP=0`（0038 を切る = series v29）、`ARES_CMD_LOG=1`（メガバイト 5 のリストの各コマンドに CMD 行: アドレス、コード、モデルのクロック、先頭ワード。`=2` で全ワード）、`T_BUSYCNT=1`（DPC_BUFBUSY / PIPEBUSY の読み出しを「モデルに仕事がある間の RDP クロック」にする）、`ARES_FEAT_LOG=1` の FEAT 行に `wrap=`（一周した画素数）。
    テスト ROM の決まり: (1) libdragon の `display_close` 後のブランク状態は「VI オフ」ではない（起動ごとに VI が RDRAM を読んだり読まなかったりする: プローブ 93.7k / 96.7k）。VI オフで測るなら VI_CTRL = 0 を帰線中に書く（v49）。
    (2) RDP のリストを片に切るときは、片の終わりを DP 割り込みだけで判定しない（DPC_CURRENT = END を条件にし、片の終わりで 200 µs 待つ。v46 は Sync_Full の直後の START / END 書き込みでもう一度割り込みが見えて停止した）。RDP が読んでいないかもしれないリストを書き換えない。
    (3) 実機の DPC_BUFBUSY は、最後に読み込んだコマンドの実行中を数えない（片の時間には使えない）。DPC_PIPEBUSY は Sync_Full の後しか止まらない。(4) F3DEX2 が書く Sync_Full は 0xE9…（下位 6 ビットが 0x29）。
44. series v31（パッチ 0039）の確認: `rdp_timing/task_timing_v49/compare.py 実機.txt ares.txt [-v]`（単位ごと。ares 側は `T_BUSYCNT=1`）、`rdp_timing/v75/compare.py 実機.txt ares_reference.txt [-v]`（再生リスト 9 本、単位ごと）、`rdp_timing/task_timing_v47/compare.py`（9 タスクのリスト全体）、`tools/evalall.sh TAG BIN`（再生リスト 29 本。BIN は `/home/claude/bin` の下の名前だけ）。
    出力は `rdp_timing/replay_v32/`（`compare_v49*.txt`、`compare_v75*.txt`、`compare_v47_0039.txt`、`v47 / v49 / v75_ares_0039.txt`、`fit_v75.txt`、`evalall_edgerows.txt`、`games_v31.txt`）。
    解析: `tools/tt49cls.py ares.txt`（v49 の三角形を描く行数・数えられていなかった行の数で分類）、`tools/tt75fit.py ares.txt…`（v75 の三角形をスパンの種類ごとに「定数 + 行数 × 係数」で整理。全ワードの記録 `cmdlog_v75.txt` が必要 = ハーネスの `ARES_CMD_LOG=2` で v75 の ROM を実行して作る）。
    ハーネス: `T_EDGEROWS=0 T_WRAPROW=0 T_ZSP=10 T_ZSPW=5 T_WOTRI=0 T_BLTRI=0 T_BLSPW=7`（0039 を切る = series v30）。`ARES_CMD_LOG` はメガバイト 5 と 7 のリストを記録する。
    テスト ROM の決まり: プリミティブ単位の測定は「組 − 単独」で取る（片ごとの固定分が打ち消し合う）。単位の合計はリスト全体より 1〜2% 小さく出るので、三角形あたりの定数はリスト全体でも確かめる。
45. series v32（パッチ 0040）の確認: `rdp_timing/cpu_timing_v19/compare.py 実機.txt [ares.txt]`（既定の `ares_reference.txt` = series v32、`ares_reference_v31.txt` = series v31）、`tools/bar_events.py`（BAR のログをイベント単位で実機と比較。`bar_tasklog/` の `.srm` の名前はスクリプト内）、task_timing v33 の L 行（負荷のループの周回数 = CPU 自身の 1 周の時間）。
    出力は `rdp_timing/replay_v32/`（`compare_v19_v31.txt`、`compare_v19_0040.txt`、`v19_ares_0040.txt`、`v33_ares_0040.txt`、`bar_events_v31.txt`、`bar_events_v32.txt`、`games_v32.txt`）。
    ハーネス: `T_ROWCPU=0` で series v31（データ充填の待ち 5・追い出し 6 に戻る。上書きは `T_STALLD2`、`T_WBSYNC2`）。`T_ROWFILL=データ同,データ別,命令同,命令別`（クロック = 半サイクル）、`T_ROWSTORE`、`T_ROWWB`、`T_ROWVI`。`ARES_IRQ_LOG=1` の IRQ / SPW 行（割り込みと CPU の SP_STATUS 書き込みごとに、バス時刻と命令充填・データ充填・書き戻しの累計）。
    注意: ハーネスのノブのファイルの値とコアの定数は、パッチを作るたびに突き合わせる（`T_FILL_W=17` とコアの 25 が 0008 以来食い違っていた）。リコンパイラは割り込みをブロックの終わりまで取らないので、割り込みの往復を測るテスト ROM の基準はインタプリタ（`ARES_INTERPRETER=1`。ただしハザードは課金されない）で取る。
46. series v33（パッチ 0041）の確認: `rdp_timing/cpu_timing_v20/compare.py 実機.txt [ares.txt]`、`rdp_timing/cpu_timing_v22/compare.py 実機.txt [ares.txt]`（既定の `ares_reference.txt` = series v33、`ares_reference_v32.txt` = series v32、v20 の `ares_reference_interpreter.txt` = インタプリタ）。
    出力は `rdp_timing/replay_v32/`（`compare_v20_v32.txt`、`compare_v20_0041.txt`、`compare_v22_v32.txt`、`compare_v22_0041.txt`、`compare_v19_0041.txt`、`v19 / v20 / v22_ares_0041.txt`、`games_v33.txt`、`bar_events_v33.txt`）。
    `tools/recompiler_check.c`: インタプリタとリコンパイラで同じコードの時間を比べる libdragon の ROM のソース（結果は stderr。ブロック内の分岐先の命令キャッシュミスが両方で数えられることの確認）。
    ハーネス: `T_V20=0` で series v32 の命令の値段、`T_V22=0` で v20 だけの中間版（ロード → ロード常に +1、例外の値段なし）。`T_LL=0〜3`（ロードの後の待ち: 0 なし、1 同じ rt のロードだけ、2 ロード → ロード常に、3 = フィールド一致、既定）、`T_EXC` / `T_ERET`（例外 / eret のサイクル、既定 2 / 2）、`T_DMACPU`（CPU が起動した SP DMA の開始の遅れ、クロック。既定 0 = 不採用）。`ARES_EXC_LOG=1` の EXC / ERET 行（例外ごとの時刻と命令充填・データ充填の累計）。
    注意: CPU のテスト ROM は、ケースごとに開始行を書いて保存してから実行する（v21 は最後に 1 回だけ保存する作りで、実機で止まって何も残らなかった）。危ないケース（例外、割り込み）は最後。同じレジスタと別のレジスタの対でテストする。
47. series v34（パッチ 0042〜0045）の確認: `rdp_timing/cpu_timing_v23/compare.py 実機.txt [リコンパイラ.txt [インタプリタ.txt]]`（C 行は `ares_reference.txt`、S・I 行は `ares_reference_interpreter.txt` と比べる。`_0042` つきは 0042 のモデル）、`rdp_timing/cpu_timing_v24/compare.py`・`rdp_timing/cpu_timing_v25/compare.py 実機.txt [ares.txt]`（`ares_reference.txt` = series v34、`_0043` / `_0044` つきはその時点のモデル）。
    ロガー v6: `bar_tasklog/hook.S`（`hook6.bin` / `hook6_idle.bin`。ビルド方法はロガー v5 の項と同じ）、`python3 tools/bar_events6.py 実機.srm [モデル.srm]`（オーディオ終了 → dispatch → eret → osWritebackDCacheAll → osSpTaskLoad → 開始の区間ごと）。モデルのログは `bar_tasklog/ares_v80_log6.srm` / `_idle.srm`。
    出力は `rdp_timing/replay_v32/`（`compare_v22_0043.txt`、`compare_v23_0042.txt` / `_0043.txt`、`compare_v24_0043.txt` / `_0044.txt` / `_0045.txt`、`compare_v25_0044.txt` / `_0045.txt`、`bar_events6_0044.txt` / `_0045.txt`、`games_v34.txt`）。
    ハーネス: `T_SCLK=0`（レジスタの読みをシステムクロックに揃えない、読み 21.5 / MI 11 サイクル）、`T_IRQX`（割り込みの上乗せ、既定 1）、`T_DMAHALT=0`（RSP 停止中の DMA の値を使わない）、`T_DMACROSS`（行をまたぐ分、既定 23 クロック）、`T_V24=0`（cache 命令は書き戻しを待つ = 0043）、`T_V25=0`（ライトバッファ 1 本 = 0044）、`T_WBHOLD`（バッファの場所が空くまで、既定 22 クロック）。全部切ると series v33 + 0042。
    注意: コアの構文確認は `n64.cpp` を対象にする（`rdp.cpp` だけでは CPU 側の誤りを見落とす）。CPU から別スレッドの状態を nop の列の後で読む測定と割り込みの測定は、モデルの基準をインタプリタで取る。モデルの値が実行ごとに動くのに実機が動かないときは、定数を足す前にスレッドの進め方を疑う。
48. series v35（パッチ 0046〜0048）の確認: `rdp_timing/task_timing_v50/compare.py 実機.txt [モデル.txt] [-v]`（RSP の書き込みの間の待ち、RSP の先行量、読み出し位置が動かない時間）、`rdp_timing/task_timing_v51/compare.py 実機.txt [モデル.txt] [-v]`（停止を 1 つずつ。末尾の by condition が条件別の「2 回目のクリアが終わる時刻」と、対応がつく停止の差。`ares_reference.txt` = 0048、`ares_reference_0047.txt` = 0047）。
    出力は `rdp_timing/replay_v35/`（`compare_v50_0046.txt` / `_0047.txt`、`compare_v51_0047.txt` / `_0048.txt`、`bar_events_0048.txt`、`games_v35.txt`）。
    ハーネス: `T_CURSTEP=0`（DPC_CURRENT を範囲の中で仕事量に比例して進める = series v34）、`T_CURLEAD`（読み出し位置の先読みのバイト数、既定 0。実機は 184〜256）、`T_DELAYHEAD=0`（遅延を待ち行列の末尾に足す = 0047）。
    注意: レジスタの読みごとに実行される処理は O(1) にする（0046）。シリーズの前に libdragon 製の ROM でホスト速度をモデルあり / なしで比べる。task_timing の ROM の出力バッファは 512 KB（v51 は Q 行を 2 条件に絞り、停止は S 行で別に出す）。
49. series v36（パッチ 0049〜0057）の確認。コマンドごとの時間（task_timing v56 以降の P 行）の解析:
    - `tt56cls.py`（クラス別の表。`OFF` = 最初の読み出しまでの語数（v56 は 30、v57 以降 0）、`BASE` = リストの先頭アドレス（既定 0x500000、DK64 の v58 は 0x100000）。モデルのコマンドのログはハーネスの `ARES_RANGE_LOG=0` の RANGE 行: `replay_v36/range_v5[678]_0057.txt.gz`、`range_v68_0057.txt.gz`）、`tt58fit.py`（3 データ別々と合算の最小二乗）、`tt58nontri.py`。
    - `tt60kind.py 実機.txt モデル.txt`（負荷あり / なしの比を種類別に。`ROWS` = 行名のカンマ区切り、`NAMES` = リストの絞り込み）、`tt62event.py`（比を「1 回あたりのクロック」に直す: 1 周 ×（1 − 1 / 比）× 4/3、実機とモデルそれぞれの 1 周で）、`tt60head.py`（先頭のクリア / 中間 / 末尾）、`tt67task.py 実機 32 モデル 0`（RSP のタスクと同時の行）。
    - リスト全体: `tt_rows.py 実機.txt モデル.txt…`、`tt55sections.py`（v55 の区間別）。BAR: `bar_scenes.py`（ログ入り ROM の場面別の busy / dp）、`bar_plain_scenes.py`（無改造 ROM、`ARES_TASK_LOG=1` の TASK start 行から場面別のフレーム数。実機の録画の値は 231 / 329 / 409 / 367 / 347 / 482）。
    - ハーネスのノブ: `T_VIFILL`、`T_VISPANC` / `T_VISPANZ`、`T_VIRECT`、`T_ROWKIND`、`T_CMDLOSS`（1 = コマンドごとの表の値、2 = 全転送で描画以外 0、3 = データ充填のみ、4 = 既定）、`T_IDLE` / `T_IDLEI`、`T_IDLEVI` / `T_IDLEVII`、`T_ROWIDLE` / `T_ROWIDLEI`、`T_WBMORE` / `T_WBIDLE`、`T_PLACEKIND`、`T_COLD` / `T_COLI` / `T_DEPD` / `T_DEPI` / `T_VIIDLE`、`T_VIXD`（SP DMA の VI の倍率）、`T_ZWIDEFULL`、`T_SPANFIT`（2 / 3 = 不採用の単価の項）、`T_CURLEAD`。ログ: `ARES_RANGE_LOG=N`、`ARES_BIGTRI_LOG`、`ARES_CPUSTAT=1`（CPU の転送が RDP に課した clocks を種類・行・メガバイト・描画 / それ以外で集計）。
    - 出力は `rdp_timing/replay_v36/`（`per_kind_*`、`per_event_*`、`groups_*`、`task_v67_*`、`regress_*`、`games_00NN.txt`、`cpustat_*`、`bar_plain_scenes_0057.txt`、`span_fit_*`）。
    注意: 「VI なし」は VI_CTRL = 0 で作る（display_close の状態は ROM によって VI が残る）。密なループの t_dp は DP 割り込みの検出が 256 周ごと。8 MiB のゲームの再生 ROM では、ヒープに残るものは display_init の前に確保する。
50. task_timing v69 / v70 と CPU 側の 1 周の時間（パッチ 0058）
    - `task69.py <結果> <N> …`（`RANGE=` にモデルの RANGE ログ。`rdp_timing/replay_v36/range_v56_task69.txt.gz` を展開して渡す）: 充填 1 回あたりの RDP のクロック、RSP 停止 → タスク実行中。
    - `t69cmp.py <実機> <モデル>…`: v69 の行のリスト全体の t_sp / t_dp / 充填回数。
    - `tt_rounds.py <実機> <モデル>`: 密なループの 1 周の時間（t_dp ÷ 充填回数）。`tt35fills.py`: v35 の負荷ループの周回数と 1 回あたりの損失。
    - ハーネスのノブ: `T_TASKIDLE`（タスク実行中は描画以外のコマンドの横のデータ充填も描画と同じ損失）、`T_STALLMB=色なし,色あり,デプスなし,デプスあり,VI,リスト`（0058 の値の上書き）、`T_STALLD2`（データ充填の待ち、サイクル）。
    注意: データキャッシュの 1 行は 16 バイトなので、16 バイト刻みの歩きは毎回充填になる。v35 の `idle+bigfifo+frozen` の行の「loads」は RDP を止めている間の周回数で、RDP の動作中の回数ではない。
51. task_timing v70〜v73 と描画以外のコマンドの横の充填（パッチ 0059）
    - `tt70rounds.py <実機> <モデル>…`: 密なループの 1 周の時間（T 行の最後の列 = 周回数）。`tt71rounds.py <実機> <モデル> [行]`: 読み出し位置の停止の長さ別の 1 周の時間（P 行 `tick.語数.周回数`）。
    - `tt72fills.py <結果>…`: v72 / v73 の充填 1 回あたりのクロック（（負荷ありの t_dp − なし）÷ L 行の 7 列目 × 4/3）。
    - `tt60kind.py` は `off_short_*` の行を `off_short` を基準に読む。P 行の読み込み（`tt56cls.py` ほか）は 3 つ目の欄を無視する。
    - ハーネスの既定値: `T_IDLE` 2.1、`T_IDLEVI` 10.6、`T_ROWIDLE` 3.9（0058 までは 0 / 6.5 / 2.3）。
    注意: **DPC_CURRENT などのレジスタを毎周読むループでは、ロード・設定コマンドの横の充填の値は読みと充填の位置関係で 0.9〜4.2 クロックに動く。** この種の値は Cause で待つループ（v35 / v72 の形）で測る。v72 の `_nodraw` のリストは No_Op が時間の 3〜4 割を占める。
52. task_timing v73 / v74（パッチ 0060）
    - `tt72fills.py` は v73 の行（`_i32` / `_i8192` / `_s16`）も読む。`tt74kinds.py <結果>…`: v74 の種類別（大きい三角形 / 小さい三角形 / 矩形だけを残したリスト）の充填 1 回あたりのクロック。
    - ハーネスの既定値: `T_IDLEI` 2.1、`T_IDLEVII` 5.6、`T_ROWIDLEI` 4.6、`T_WBIDLE` 0.7。`T_DRAWTRIM=a,b`（三角形・矩形の横の充填から a − b ×（scale − 1）クロックを引く。既定 0 = なし。0.8,0.8 で v72 / v73 に合うが v35・DK64・MGC に合わないので不採用）。
    注意: モデルの充填の課金は「前のフレームの平均」なので、リストを書き換えた行（v72〜v74）のモデルの値は直前の行のリストの影響を受ける。種類別の値は実機の値を使う。
53. task_timing v74 / v75（パッチ 0061）
    - `tt74kinds.py`（v74）、`tt72fills.py`（v75 の行とリスト名も読む）。
    - ハーネスの既定値: `T_DRAWTRIM` 0.8,1.0（0,0 で 0060）。
    注意: **一定間隔のループで測った充填の損失は周期で約 1 クロック動く**（31 tick 周期の v35 / v37 の空きなしの行は 8.6〜9.1、38 tick 周期の v74 と空きありの v37 は 7.5〜8.1）。ゲームに使う値は空きあり（不定間隔）の行で確かめる。
54. task_timing v75 / v76（パッチ 0062）
    - `tt72fills.py <結果>…`（リスト名は結果から読む）。
    - ハーネスの既定値: `T_DRAWBASE` 6.2（0 で 0061 = 表のフレーム平均）。
55. task_timing v76 とパッチ 0063（series v37）
    - `tt72fills.py`（v76）。出力 `rdp_timing/replay_v36/fills_v76.txt`、`games_0063.txt`。
    - ハーネスの既定値: `T_DMA_CPUX` 45（充填が SP DMA を遅らせるシステムクロック）、`T_DMA_CPUXW` 31（ライトバック）。54 / 54 で 0062。
    - `T_TASKX` の既定値 0.35（0064。0.6 で 0063）。出力 `games_0064.txt`。
    - series v37: パッチ 0001〜0064 + 9999（"Apply after 0064"）。
56. task_timing v77 / v78 とパッチ 0065
    - `python3 tools/tt72fills.py hw/task_timing_v78_ntsc_001.txt <モデルの結果>...`: 充填 1 回の損失（L 行 7 列目が 0 の行は 6 列目を使う）。出力例 `rdp_timing/replay_v36/fills_v78.txt`（実機 / 0064 / 0065）。
    - モデルの実行: `bash runrom.sh <ROM のディレクトリ> task_timing_v78.z64 OUT headless`（約 100 秒）。ハーネスのノブ: `T_TASKX`（RSP 非停止での上乗せ、既定 0）、`T_TASKDMA`（SP DMA 転送中の上乗せ、既定 8.3）。
    - 停止試験の結果は実機ファイルの `# v78 halt test` の行。
    - series: パッチ 0001〜0065 + 9999（"Apply after 0065"）。
57. task_timing v79 / v80 とパッチ 0066
    - `python3 tools/tt79diff.py <実機> <モデル>...`: 「転送の再生 − RSP 停止」などの行の差（v78、v79 の結果に使える）。出力例 `rdp_timing/replay_v36/diff_v79.txt`。
    - `python3 tools/tt80kinds.py <結果>...`: v80 の行ごとの t_dp と、コマンドの種類ごとの内訳（ロード、同期、その他、No_Op）。出力例 `kinds_v80_model.txt`。
    - ハーネスのノブ: `T_TASKDMAFLAT`（SP DMA 転送中の上乗せ、VI の倍率の外、既定 11.5）、`T_TASKDMA`（倍率の内、既定 0）。
    - series: パッチ 0001〜0066 + 9999（"Apply after 0066"）。
58. task_timing v80〜v82
    - `python3 tools/tt81rows.py <実機> <モデル>`: 行ごとの t_dp（実機 / モデル）、`_allnop` の直線（tick = a + b × ワード数）、同期 1 回の時間。出力例 `rdp_timing/replay_v36/kinds_v81.txt`。
59. task_timing v83 とパッチ 0067
    - ハーネスの `ARES_PREFETCH=1`: 凍結中の RDP に渡されたリストの先頭 30 ワードを、渡された時点の内容で実行する。**v72 以降のテスト ROM の `_nodraw` などの行（リストを No_Op に書き換える行）をモデルで再現するときは必ず付ける。** ゲームの実行には不要。
    - `python3 tools/tt72nodraw.py <実機> <モデル>...`: 描画なしの行の転送 1 回あたりの損失。出力例 `rdp_timing/replay_v36/nodraw_v72_0067.txt`。
    - `ARES_CMD_LOG=2`: megabyte 5 のリストのコマンドごとの課金クロック（`CMD アドレス コード クロック ワード`）。
    - series: パッチ 0001〜0067 + 9999（"Apply after 0067"）。
60. task_timing v84 / v85
    - `python3 tools/tt84fit.py <実機> <モデル>`: 種類ごと（ロード・設定 / 大きい三角形 / 小さい三角形 / 塗りつぶし矩形 / テクスチャ矩形）の課金の差の回帰。出力例 `rdp_timing/replay_v36/fit_v84.txt`。
    - `tools/tt72fills.py` は途中で止まった結果（行の欠け）も扱える。
61. パッチ 0068、task_timing v85 / v86、ロガー v7
    - `python3 tools/tt_rms.py <実機> <モデル>... [-- 行名の一部...]`: 転送ありの行の「モデル − 実機」の平均と rms。
    - ハーネスのノブ: `T_TEXIDLE`（テクスチャ矩形を描画なし扱い、既定 1）、`T_KINDD` / `T_KINDI`（"大きい三角形,小さい三角形,塗りつぶし矩形,テクスチャ矩形" の加算、既定 -0.3,1.3,1.6,0 / -0.1,0.6,0.6,0）。
    - ロガー v7: `bar_tasklog/hook.S` を `-DCOMPACT -DDELAY_VI=n` でビルド（`hook7_s3.bin` = 1330、`hook7_s5.bin` = 2915）。使い方は `bar_tasklog/README_v7.md`。モデルのログ: パッチ ROM を 6900 フレーム実行し、RAM ダンプの 0x710000〜0x717FFF を `decode_tasklog.py` に渡す。
    - series: パッチ 0001〜0068 + 9999（"Apply after 0068"）。
62. パッチ 0069、task_timing v86 / v87、ロガー v7 の実機ログ
    - `python3 tools/tt86tasks.py <実機> <モデル>`: タスクごとの t_sp / t_dp（3 通りの実行）と、RDP の横の RSP の遅れ。
    - `python3 tools/bar_scenes7.py <実機の frames> <モデルの frames> [最初の場面番号]`: ゲーム内ロガーの場面ごとの比較（同じ VI 数の区間）。出力例 `rdp_timing/replay_v36/bar_scenes_0069.txt`。
    - ハーネスのノブ: `T_CURLEAD`（DPC_CURRENT の先読みバイト数、既定 200）、`T_SVLEAD=1`（START_VALID も先読みに合わせる。効果なし、既定 0）。
    - series: パッチ 0001〜0069 + 9999（"Apply after 0069"）。

63. task_timing v87 の結果、task_timing v88（モデルの変更なし）
    - `python3 tools/tt87classes.py <実機> <モデル>`: 高さクラスごとの三角形 1 個あたりのクロック（実機 / モデル / 差）と合計。出力例 `rdp_timing/replay_v36/classes_v87.txt`。
    - ハーネス: `ARES_TRI_LOG=1` で三角形ごとに TRI 行（モード、スパン数、ピクセル数、ライン数、クロック、深度テストの通過数）を stderr に出す。`ARES_CMD_LOG=1` の `CMD …… 29`（Sync_Full）と合わせて実行ごとに区切る。保存例 `rdp_timing/replay_v36/tri_v87_0069.log.gz`、`tri_v88_0069.log.gz`。
    - `python3 tools/tt87tri.py <実機> <モデル> <三角形ログ>`: v87 のクラスごとのモードの比率、スパン数、ピクセル数と、モード別の差の当てはめ。出力例 `rdp_timing/replay_v36/modes_v87.txt`。
    - `python3 tools/tt88modes.py <実機> <モデル> [三角形ログ]`: v88 のモード × クラスごとの三角形 1 個あたりのクロック、部分の和と全三角形の行の差、モード別の「1 個あたり + 1 スパンあたり」の当てはめ。
    - series: パッチ 0001〜0069（変更なし）+ 9999（`ARES_TRI_LOG` を追加、"Apply after 0069"）。
64. task_timing v88 の結果、task_timing v89（モデルの変更なし）
    - `python3 tools/tt88modes.py hw/task_timing_v88_ntsc_001.txt rdp_timing/task_timing_v88/ares_reference.txt <(zcat rdp_timing/replay_v36/tri_v88_0069.log.gz)`: 出力 `rdp_timing/replay_v36/modes_v88.txt`。
    - `python3 tools/tt88context.py <モデルの結果> <三角形ログ .gz>`: モデルが各モード・クラスの三角形に課す時間の「全三角形の行 − 単独の行」と、深度テストの通過率。出力例 `rdp_timing/replay_v36/context_v88_model.txt`。
    - `python3 tools/tt89prefix.py <実機> <モデル> [三角形ログ]`: v89 の区間（描画コマンド 16 個）ごとの時間（実機 / モデル / 差）、区間の構成、スパン数・ピクセル数・通過率、種類ごとの合計。モデルの三角形ログ `rdp_timing/replay_v36/tri_v89_0069.log.gz`。
    - series: パッチ 0001〜0069 + 9999（変更なし）。
65. task_timing v89 の結果（補正の候補、未採用）、task_timing v90
    - `python3 tools/tt89prefix.py hw/task_timing_v89_ntsc_001.txt rdp_timing/replay_v36/model_v89_0069.txt <(zcat rdp_timing/replay_v36/draw_v89_0069.log.gz)`: 出力 `rdp_timing/replay_v36/prefix_v89.txt`。候補での出力 `prefix_v89_candidate.txt`（モデル結果 `model_v89_candidate.txt`）。
    - `python3 tools/tt89fit.py <実機> <モデル> <描画ログ .gz>`: 区間ごとの差の最小二乗（項の組み合わせ別）。出力 `rdp_timing/replay_v36/fit_v89.txt`。
    - ハーネス: `ARES_TRI_LOG=1` に RECT 行（矩形: fill、モード、行数、幅、クロック）と TRI 行の `hid=`（全ピクセルが落ちたスパン数）を追加。
    - ハーネスのノブ（既定はオフ = コアと同じ）: `T_CTRI`（モード c の三角形 1 個、候補 −31）、`T_HIDTRI`（スパンがすべて落ちる三角形、候補 36）、`T_BPASS` / `T_BWIDE`（通るモード b のスパン、候補 6 / 0.48）、`T_TEXSCALE`（ブレンドの矩形のスパン、候補 1.04）、`T_ASCALE`（モード a の通る分、候補 1.03）。
    - 候補の結果: `rdp_timing/replay_v36/games_candidate_v89.txt`、`bar_scenes_candidate_v89.txt`、`tasks_v86_candidate.txt`、コアへの差分 `candidate_v89_core.diff`（series には含まれない）。
    - `python3 tools/tt90place.py <実機> <モデル>`: v90 の場所別の t_sp / t_dp と配置試験の行。
    - series: パッチ 0001〜0069（変更なし）+ 9999（上記のログとノブを追加、"Apply after 0069"）。
66. task_timing v90 の結果、task_timing v91（モデルの変更なし）
    - `python3 tools/tt90place.py hw/task_timing_v90_ntsc_001.txt rdp_timing/task_timing_v90/ares_reference.txt`: 出力 `rdp_timing/replay_v36/place_v90.txt`。
    - v91 の再生表: task_timing v90 を `ARES_TASK_LOG=1 ARES_DMA_LOG=1` で走らせた標準エラー出力（`TASK start` と `DMALOG` の行）から `python3 rdp_timing/task_timing_v91/make_dmas91.py ログ 出力先` で作る。作成済みの表は `rdp_timing/task_timing_v91/dmas/`（ビルド時は `filesystem/` に置く）。
    - `python3 tools/tt91replay.py <実機> <モデル>`: 再生の行ごとの転送数、t_dp の増加、転送 1 回あたりの RDP クロック（実機 | モデル）。
    - series: パッチ 0001〜0069 + 9999（前回から変更なし）。
67. パッチ 0070、task_timing v91 の結果、task_timing v92
    - `python3 tools/tt91replay.py hw/task_timing_v91_ntsc_001.txt <モデル>`: 出力 `rdp_timing/replay_v36/replay_v91.txt`（0069）、`replay_v91_0070.txt`（0070）。
    - ハーネスのノブ: `T_DMAGAPVI`（VI が絵を読んでいるあいだの間隔の項の倍率、既定 0 = コアと同じ。1 で 0069 まで）、`T_DMASCALE`（転送の単価の倍率、既定 1）、`T_DMAGAPX`（間隔の項の倍率、既定 1）。採用しなかった合わせ直し: `T_DMASCALE=0.94 T_DMAGAPX=0.87 T_VIXD=1.67`（差分 `rdp_timing/replay_v36/candidate_dma_refit_core.diff`）。
    - ゲーム: `rdp_timing/replay_v36/games_0070.txt`、`bar_scenes_0070.txt`、モデルのロガー出力 `bar_tasklog/ares_0070_s3_frames.txt` / `_s5_`。
    - `python3 tools/tt92progress.py <実機> <モデル>`: v92 の各行の t_sp / t_dp、RDP が RSP を待った時間、リストの 1/8 ごとの「渡した時刻 / 読んだ時刻」の実機とモデルの差。
    - series: パッチ 0001〜0070 + 9999（"Apply after 0070"）。
68. パッチ 0071、task_timing v92 の結果、task_timing v93
    - `python3 tools/tt92progress.py hw/task_timing_v92_ntsc_001.txt <モデル>`: 出力 `rdp_timing/replay_v36/progress_v92.txt`。`python3 tools/tt92fine.py <実機> <モデル> [分割数]`: Q 行からの細かい進み方、出力 `progress_fine_v92.txt`。
    - ハーネスのノブ: `T_VITRIND`（深度なしの 2 サイクル三角形の VI の分の倍率、既定 0.39 = コアと同じ）、`T_VITRIND1`（1 サイクル三角形、既定 1）、`T_VIRECTND`（色イメージを読まない矩形、既定 1）。
    - ゲーム: `rdp_timing/replay_v36/games_0071.txt`、`bar_scenes_0071.txt`、`bar_tasklog/ares_0071_s3_frames.txt` / `_s5_`。
    - `python3 tools/tt93kinds.py <実機> <モデル>`: v93 の描画の種類ごとの「単独の t_dp、転送数、転送 1 回あたりの損失、その種類を描いているあいだの損失」。
    - series: パッチ 0001〜0071 + 9999（"Apply after 0071"）。
69. パッチ 0072、task_timing v93 の結果、task_timing v94、series v39
    - `python3 tools/tt93kinds.py hw/task_timing_v93_ntsc_001.txt <モデル>`: 出力 `rdp_timing/replay_v36/kinds_v93.txt`（0071）、`kinds_v93_0072.txt`（0072）。[ ] 内は「その種類を描いているあいだ」の値で、再生の表のどの部分に当たるかにも依るので、実機とモデルを同じ行で比べる。
    - ハーネスのノブ: `T_DMAPLAIN` / `T_DMAPLAINVI`（書き込みだけの三角形の横の転送の倍率、既定 0.55 / 0.75 = コアと同じ。1 で 0071 まで）。
    - ゲーム: `rdp_timing/replay_v36/games_0072.txt`、`bar_scenes_0072.txt`、`bar_tasklog/ares_0072_s3_frames.txt` / `_s5_`。
    - v94 の解析: `python3 tools/tt72fills.py <実機> rdp_timing/task_timing_v94/ares_reference.txt`（負荷つきの行は接尾辞の前の行を基準にする）。
    - series v39: パッチ 0001〜0072 + 9999（"series v39 / Apply after 0072"）。

70. task_timing v94 の結果、task_timing v95（モデルの変更なし）
    - `python3 tools/tt72fills.py hw/task_timing_v94_ntsc_001.txt rdp_timing/replay_v36/model_v94_0072.txt`: 転送 1 回あたり RDP が失うクロック。出力 `rdp_timing/replay_v36/fills_v94.txt`。
    - `python3 tools/tt94cpuside.py <実機> <モデル>`: 同じ測定から、負荷 1 回が CPU 自身にかかる時間（負荷ありの 1 周 − 負荷なしの 1 周、tick）。出力 `cpu_side_v94.txt`、`cpu_side_v72_v74.txt`（v72〜v74 の再集計）。
    - `python3 tools/tt95cpu.py <結果>...`: v95 用。RCP が休んでいるとき（W 行）と RDP の横（t_dp ÷ L 行の周回数）の 1 周、その差。
    - ハーネスのノブ（series v39 の 9999 には未収録。次の series で入る。既定は現状と同じ）: `T_CPUPLAIN` / `T_CPUPLAINVI`（書き込みだけの三角形の横の CPU 充填の課金の倍率、既定 1）、`T_STALLADJ=a,b,c,d,…`（RDP の横の CPU の待ちに足すサイクル 12 個: データ充填、命令充填、書き戻しの順に、それぞれ 描画の横 VI オフ / VI あり、それ以外 VI オフ / VI あり）。
    - 試行の結果: `rdp_timing/replay_v36/model_v94_plain50.txt`、`games_cpu_stall_trial_v94.txt`、`bar_scenes_cpu_stall_trial_v94.txt`。

71. task_timing v95 の結果、パッチ 0073・0074、task_timing v96、series v40
    - `python3 tools/tt95cpu.py hw/task_timing_v95_ntsc_001.txt <モデル>`: 休止時（W 行）と RDP の横の 1 周、その差。出力 `rdp_timing/replay_v36/cpu_v95.txt`（モデル 0074）。
    - `python3 tools/tt95plain.py <実機> <モデル>...`: 書き込みだけの三角形を描いているあいだ（`_x` − `_nodraw`）と描画全体（リスト − `_nodraw`）の、転送 1 回あたりの RDP の損失。出力 `plain_v95.txt`（実機、0072、0074）。
    - `python3 tools/tt72fills.py` の出力: `fills_v95.txt`（実機、0072、0074）、`fills_v94_0073.txt`（実機、0072、0073）。
    - ハーネスのノブ: `T_CPUPLAIN` / `T_CPUPLAINVI`（既定 0.24 / 0.35 = コアと同じ。1 で 0072 まで）。`T_CTRI` / `T_HIDTRI` / `T_BPASS` / `T_BWIDE` / `T_ASCALE` / `T_TEXSCALE` の既定は 0074 の値（−31 / 36 / 6 / 0.48 / 1.03 / 1.04。0 / 0 / 0 / 0 / 1 / 1 で 0073 まで）。`T_STALLADJ` は既定オフのまま（試行用）。
    - ゲーム: `games_0073.txt`、`bar_scenes_0073.txt`、`games_0074.txt`、`bar_scenes_0074.txt`、`bar_tasklog/ares_0073_s3_frames.txt` / `_s5_`、`ares_0074_…`。RDP 単独 6 リスト: `tasks_v86_0074.txt`。
    - `python3 tools/tt96cpu.py <結果>...`: v96 用。間隔の分（1.5 tick × 間隔の周回数、J 行と W 行）を引いた 1 周から、休止時、RDP の横、待ち、RDP の損失を出す。
    - テスト ROM を作るときの注意: `load_wait` のループの中に変数を足すとコードの配置が変わり、命令充填の行の 1 周に余分な転送が 2 回入ることがあった（v96 の最初のビルド。モデルで休止時の `_i32` が約 32 tick であることを確認してから送る）。
    - series v40: パッチ 0001〜0074 + 9999（"series v40 / Apply after 0074"）。

72. task_timing v96 の結果、パッチ 0075・0076、MGC の新しい録画、task_timing v97
    - `python3 tools/tt96cpu.py hw/task_timing_v96_ntsc_001.txt <モデル>...`: 行ごとの休止時 / RDP の横 / 待ち / RDP の損失。出力 `rdp_timing/replay_v36/cpu_v96.txt`（実機、0074、0076）。
    - `python3 tools/tt96sum.py <実機> <モデル>`: 上を VI の状態・描画あり / なし・負荷別にまとめ、実機 − モデルを出す。出力 `sum_v96_0074.txt`、`sum_v96_0076.txt`。
    - ハーネスのノブ: `T_FILLSTALL=a,…`（8 個: データ充填の 描画の横 VI オフ / 絵、それ以外 VI オフ / 絵、続けて命令充填。既定はコアの `CPU::FillStall`。`4,4,4,4,6,6,6,6` で 0074 まで）、`T_TRIMPICTURE`（既定 1。0 で 0075 まで）、`T_IDLEOFF`（VI が絵を読んでいないあいだの、描画以外の横のデータ充填の課金。既定 −1 = 使わない。試行用）、`T_STALLADJ`（既定オフ、試行用）。
    - `python3 tools/video_stream.py 録画.mp4 out.npz`: 録画の 1 枚ごとの差（480×270 グレー、絵の範囲）と明るさ。長い 1080p の録画でもメモリに載せずに処理する。`hw/mgc_video_20261129_diffs.npz` がその出力（録画そのものは同梱していない）。
    - `python3 tools/mgc_events.py hw/mgc_video_20261129_diffs.npz <モデルのタスクログ>...`: MGC 2011 デモ（無改造 ROM）のロードの切れ目と「@」を、最初のパートの開始からの VI で並べる。モデルのタスクログは `ARES_TASK_LOG=1 headless mgc_2011.z64 11000 2>&1 >/dev/null | grep "^TASK start"`。出力 `rdp_timing/replay_v36/mgc_video_events.txt`。
    - ゲーム: `games_0076.txt`、`bar_scenes_0076.txt`、`bar_tasklog/ares_0076_s3_frames.txt` / `_s5_`。
    - ダンプの注意: BAR は 1 フレームのグラフィックタスクが譲り（yield）のあとで再開されるので、`TASK start` はフレームごとに 2 回出ることが多い。`ARES_DUMP_TASK` には同じ sync 番号の 1 回目の gfx 番号を指定する（2 回目は再開で、単独では再生できない）。
    - パッチ 0001〜0076 + 9999（"series v41 / Apply after 0076"）。series zip は v40（0074 まで）のまま。

73. task_timing v97 の結果、パッチ 0077、task_timing v98
    - `python3 tools/tt86tasks.py hw/task_timing_v97_ntsc_001.txt rdp_timing/replay_v36/model_v97_0076.txt`: 6 行（実タスク / 1 MiB FIFO / RSP 単独・RDP 単独）。出力 `tasks_v97.txt`。
    - `python3 tools/tt97prefix.py <実機> <モデル>`: 描画コマンド n 個で切ったリストの時間（`q_off_pNNNN` または `kNNNN_pNNNN` の行）、モデル − 実機の累積、区間ごとの増分（クロック）、区間の描画の種類。出力 `prefix_v97.txt`。v98 にもそのまま使える。
    - モデルの三角形の記録: `rdp_timing/replay_v36/tri_v97_0077.log.gz`（`ARES_TRI_LOG=1 ARES_TASK_LOG=1`、k4230 / k4769 / k5000 の RDP 単独を 2 回ずつ。TRI / RECT 行は描画コマンドの順で、1244 / 368 / 374 行ずつ）。
    - ハーネスのノブ: `T_JRWAIT`（既定 1。0 で 0076 まで）。
    - ゲーム: `games_0077.txt`、`bar_scenes_0077.txt`。パッチ 0001〜0077 + 9999（"series v41 / Apply after 0077"）。series zip は v40（0074 まで）のまま。

74. task_timing v98 の結果（モデルの変更なし）、ロガーについての訂正、task_timing v99
    - `python3 tools/tt98tri.py hw/task_timing_v98_ntsc_001.txt rdp_timing/replay_v36/model_v98_0077.txt <(zcat rdp_timing/replay_v36/tri_v97_0077.log.gz)`: 隣り合う行の差（三角形 1〜2 個）の実機・モデルと、モデルの三角形の記録の内容。出力 `tri_v98.txt`。`tools/tt97prefix.py` の出力は `prefix_v98.txt`。
    - `python3 tools/bar_onevi.py hw/bar_tasklog7_s3_hw_001_frames.txt bar_tasklog/ares_0077_s3_frames.txt [フレーム数 [窓]]`: 場面に沿って、1 VI のフレームの数とその dp を実機とモデルで並べる。出力 `bar_onevi_s3_0077.txt`。
    - 訂正: 通常のロガー（`bar_tasklog/hook.S`）は待たない。SP_STATUS をポーリングするのは `-DIDLE_CPU` の実験版だけ。
    - v99 のリストは無改造 BAR（モデル 0077）の gfx 番号 2810 / 2830 / 2968 / 2990（場面 3 の 1 VI のフレーム）。
75. task_timing v99 の結果（モデルの変更なし）、MGC の「@」の訂正、MGC のフレームごとの比較、task_timing v100
    - `python3 tools/mgc_logo.py <ロガー c のフレーム表>...`: ロゴのパートのフェードインと静止の長さ、「@」のフレーム（RSP の時間が 0.03 VI 以上上がる最初のフレーム）。フレーム表は `python3 mgc_tasklog/decode_tasklog.py hw/mgc_tasklog_hw_c_96k.srm` などで作る。
    - `python3 tools/mgc_parts.py <実機のフレーム表> <モデルのフレーム表> [刻み]`: ロガーのログをフレーム番号で突き合わせる（周期、RSP の時間、開始 → DP 割り込み）。このデモはフレーム数で進むので、同じ番号が同じ絵になる。
    - `tools/mgc_events.py`: 「@」をロゴのパートの 245 フレーム目に訂正（以前は 272 フレーム目で、31 VI 遅く数えていた）。`.gz` のログも読む。
    - rdp_timing v75 の ROM を今のモデルで再実行し、`hw/v75_ntsc_001.txt` の UW 行（リスト全体）と比べた（MGC のリスト 6 本は −0.6〜+1.2%）。
    - v100 は v96 と同じソースで、ダンプの `.meta` の `vi0` / `vi2` / `vi12` を MGC の値（0x3242 / 0x500 / 0x400）にしたもの。コードを足すとデータの配置がずれて命令充填のループが 1 周 2 転送ぶん長くなるので、変えたのは版数だけである。
76. task_timing v100 の結果（モデルの変更なし）、v99 の 2 回目、task_timing v101
    - v100 の集計: `python3 tools/tt96sum.py hw/task_timing_v100_ntsc_001.txt rdp_timing/task_timing_v100/ares_reference.txt`、`tools/tt96cpu.py`、`tools/tt86tasks.py`（出力 `sum_v100_0077.txt`、`cpu_v100.txt`、`tasks_v100.txt`）。VI ÷ VI オフは `tasks_v100.txt` の `q_game_j15` と `q_off_j15` の t_dp の比。
    - v99 の 2 回目: `hw/task_timing_v99_ntsc_002.txt`、`tasks_v99_run2.txt`（1 回目との差は最大 0.11%）。
    - v101 は v100 のソースで行の表の `ROWJ` の VI の場所を `W_OWN` → `W_MB0`（原点 0x040280）にしたもの。コードの大きさと配置は v100 と同じ（`__text_end`、`vivars`、`__bss_start` が一致）。
77. task_timing v101 の結果、パッチ 0078
    - 集計は v100 と同じ（出力 `tasks_v101.txt`、`sum_v101_0077.txt`）。v100 と v101 の `q_game_j15` ÷ `q_off_j15` の差が、VI が RDP の描いているメガバイトを読むときの上乗せ。
    - ハーネスのつまみ `T_FILLSTALLAA2=データ描画横,データほか,命令描画横,命令ほか`（既定 5.9,4.45,5.4,4.85。`4,4,6,6` で 0077 まで）、`T_VISTALLAA2`（既定 0.83。`0` で 0077 まで）。
    - 9999 の確認は `git apply --index` で行う（`headless/` が `.gitignore` に入っているため、`git add -A` では新規ファイルが落ちる）。
    - `evalgames` の出力の「the "@" frame (c 2233)」はメインのログの最後のフレームで、「@」ではない（「@」は `tools/mgc_logo.py` の 245 フレーム目）。表示名は未修正。
78. task_timing v102（MGC 自身のタスクの再生）
    - ダンプ: 無改造 MGC を `ARES_TASK_LOG=1 ARES_DUMP_TASK=<gfx 番号,…>:<dir>` で実行（3953 / 4322 / 5988 / 7790 / 8247 / 8943 / 9136。フレーム番号から gfx 番号への対応は `mgc_plain_0077.txt.gz` の `sync` と `gfx#`）。ROM の `filesystem/` には `rdram.bin` の先頭 0x440000 バイトを `.rdram` として入れる。
    - このデモのカラーバッファは 3 枚（0x500000 / 0x600000 / 0x700000）。フレームが描く先は `ARES_IMG_LOG=1` の `IMG 3f` の行で確かめる（ダンプ時点の FIFO に残っているのは 1 つ前のフレームのコマンドで、描く先が違う）。RSP の書き込み先は `ARES_DMA_LOG=1` の `DMA wr` の行。
    - ROM は 0x80598000 にリンク（`n64_high.ld`）、出力バッファは 0x80720000。モデルは RDP の描画を RDRAM に書かないので、配置の重なりはモデルの実行では検出できない。上のログで確かめること。
79. task_timing v102（途中で停止）と v103 の結果
    - `python3 tools/tt103steps.py <実機> <モデル> <三角形の記録> <リスト>:<ダンプ名>:<タスク番号> …`: 接頭辞の行の 32 コマンド刻みの区間ごとに、中身（三角形の種類、スパン、画素、ロード）と実機・モデルの時間を並べ、実機 − モデルを当てはめる。三角形の記録は `ARES_TRI_LOG=1 ARES_TASK_LOG=1` で v103 の ROM を実行したもの（`tri_v103_0078.log.gz`、タスク番号は 0 から。e7790 の全リストは 24、e8247 は 104）。リストは `ARES_DUMP_LISTS=25:25:<dir>` / `105:105:<dir>` で作る（ゲームのデータを含むので同梱していない）。
    - 同じリストを続けて測ると 1 回目だけ速いことがある（前のリストが残したシザーなどの状態）。モデルも同じになる。比較は 2 回目以降で行う。
    - v102 が止まった行（ロゴのフレームの RDP 単独）は v103 では行っていない。原因は未解明。
80. task_timing v104（合成スパン）の結果と v105
    - `python3 tools/tt104spans.py hw/task_timing_v104_ntsc_001.txt rdp_timing/task_timing_v104/ares_reference.txt`: 種類・幅ごとのスパン 1 本の時間、高さ 30 と 8 から分けた三角形 1 個あたりの分、細片と幅 1 の帯の差（出力 `spans_v104.txt`）。
    - 合成の帯は `nodraw_filter` の `SYN`（`main.c`）がリストの三角形を書き換えて作る。モデルが帯をどう数えたかは `ARES_TRI_LOG=1 ARES_TASK_LOG=1` で確かめる（ライン数ぶんのスパン、幅 × ライン数の画素）。フレームのシザーはライン 60〜420 ほどなので、帯はその内側に置く。
81. task_timing v105 の結果、規則を入れた候補（未採用）、v106
    - `python3 tools/tt105sub.py hw/task_timing_v105_ntsc_001.txt <モデルの結果>`: 幅 × 位置の表（スパン 1 本あたり）と傾いた帯（出力 `sub_v105.txt`）。
    - 候補: `rdp_timing/replay_v36/cand_0079_emptyrow_core.diff`（コア、0078 に当てる）と `_harness.diff`（ハーネスの作業ツリーに当てる。つまみ `T_EMPTYROW=書き込みだけ,ブレンド,Z比較+ブレンド,Z書き込み`、`1,1,1,1` で 0078 まで）。ハーネスでは RDP のアンチエイリアスのビットは `timing.aaEnable`（コアは `timing.antialias`）。候補での結果: `model_v105_cand0079.txt`、`model_v103_cand0079.txt`。
    - v106 の種類 `s`（パート 3 のモード）は、リストの 1 サイクルの Set_Other_Modes / Set_Combine を書き換えて作る。フレームの最初の 18 個の三角形（別のモード語）は使わない: モデルはその手前のコマンドを、リストを書き換える前に読んでしまう。
82. task_timing v106 の結果、待ちループの不具合、候補 2（未採用）、v107
    - `python3 tools/tt106tri.py hw/task_timing_v106_ntsc_001.txt <モデルの結果>`（出力 `tri_v106.txt`、候補 2 では `model_v106_cand0079v2.txt`）。
    - `python3 tools/ttrows.py 実機 モデル…`: T 行を行ごとに比べる（2 回目以降の平均、t_dp）。v103 のフレーム: `model_v103_cand0079v2.txt`。
    - **待ちループの不具合**: `load_wait` は休みを `gap` 欄から取る（v95）。v97・v103 の接頭の行（`PFX`）と v104〜v106 の合成の行（`SYN`）は同じ欄に自分のパラメータを入れていた。結果ファイルの J 行の 2 つ目の数（RDP の部分の休みのラウンド数）と L 行の `rounds2`（見た回数）で確かめられる（v106 の `s_none`: 160256 ラウンド / 43 回）。v107 から `SYN | PFX` の行は休みなし。**`gap` 欄を別の用途に使う行を足すときは `load_wait` を確かめること。**
    - `python3 tools/tt75empty.py <v75 のモデルの結果 A> <B>`: rdp_timing v75 の三角形（1 個ずつ）を画素が書かれない行で分類（出力 `units_v75_emptyrows.txt`、A = 0078 `v75_ares_0078.txt`、B = 候補 2 `v75_ares_cand0079v2.txt`）。リスト全体は `rdp_timing/v75/compare.py`。
    - 候補 2: `cand_0079_v2_core.diff` / `_harness.diff`（つまみ `T_EMPTYROW=5.7,11.9,22,25.6`（`0,0,0,0` で 0078）、`T_BLTRI1=-6,19,1.5`（`-27,0,0` で 0078）、`T_DEPTHTRI1=15,20`（`0,0` で 0078））。ゲームでの結果 `games_cand0079v2.txt`、v105 `model_v105_cand0079v2.txt`、v107 の予測 `model_v107_0078_vs_cand0079v2.txt`。
    - `python3 tools/tt107rows.py 実機 モデル`: v107 の 4 つの表（上端・下端をずらした帯、幅 0.5 画素の帯 8 ライン、本物の三角形と合計、詰めたリスト）。v107 の `SYN_DENSE`（`gap` のビット 31）は、書き換えのあとリストの No_Op を前に寄せる（最初の 30 ワードと最後の Sync_Full は動かさない）。
**配布物の区分（2026-12-01 から）**: series zip は 2 種類作る。`ares_rdp_timing_vNN.zip` = 作業用（再配布しない）、`ares_rdp_timing_vNN_public.zip` = 公開用。公開用は作業用の除外（`*.z64 *.n64 */filesystem/* */build/* */__pycache__/* *.npy */build.log`）に加えて `*.dmas */dmas/ */units.txt */segs.h */segs.txt */segs_v47.txt */compare_v48_all.txt */compare_v49_all.txt *.npz`（`*.srm` と `hook*.bin` は公開用にも入れる: ユーザー決定 2026-12-01） を除く。一覧と作り直し方は `PACKAGING.md`。ゲームやデモを動かして得た表（コマンド語、アドレスの表）や録画の派生データを新しく置くときは、この一覧と `PACKAGING.md` に足すこと。

83. task_timing v107 の結果とパッチ 0079（series v42）
    - `python3 tools/tt107rows.py hw/task_timing_v107_ntsc_001.txt <モデル>`（出力 `rows_v107.txt` = 0079、`rows_v107_0078.txt`）、`python3 tools/tt107strips.py 実機 モデル…`（測り直した帯・三角形の行ごとの比較と、8 / 30 ラインから出す 1 行あたり・固定分。出力 `strips_v107.txt` = 0078 と 0079）。モデルの結果: `rdp_timing/task_timing_v107/ares_reference.txt`（0078）、`ares_reference_0079.txt`。
    - 0079 での確認の出力（`rdp_timing/replay_v36/`）: `model_v103_0079.txt`（`tools/ttrows.py`）、`lists_v75_0079.txt`、`units_v75_0079.txt`、`v75_ares_0079.txt`、`model_v104_0079.txt`、`model_v105_0079.txt`、`model_v106_0079.txt`、`games_0079.txt`。
    - ハーネスのつまみ（0079）: `T_EMPTYROW=5.7,14,22,27`（`0,0,0,0` で 0078 まで）、`T_BLTRI1=9,14,1.5`（`-27,0,0`）、`T_DEPTHTRI1=25,30`（`0,0`）、`T_WOTRI1=10`（`0`）。対象は 1 サイクル・AA なし・色バッファの 1 行が 640 バイトを超えるとき（`sampled`）。
    - 0079 の値の決め方: 行の節約は帯の直接測定（v105〜v107）。固定分は v107 の帯（続けて並ぶ条件）と、リスト全体（v75、v103 のフレーム）。三角形 1 個ずつの値（v75）は 1 個あたり約 10 クロック低く出るので、合わせる対象にしない。
