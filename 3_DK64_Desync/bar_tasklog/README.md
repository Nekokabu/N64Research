# bar_tasklog — ビートルアドベンチャーレーシング (J) の実機フレームタイムライン記録

ゲームそのものに常駐ロガーを入れたパッチです。ゲームの libultra の 4 関数をフックして、COP0 Count 付きで

- `osSpTaskLoad`（タスク種別 1=グラフィック 2=音声、フラグ: bit0 = yield からの再開）
- `osSpTaskStartGo`（SP_STATUS の HALT クリア = RSP 起動の瞬間）
- 例外ハンドラの `send_mesg`（SP / DP / VI / AI / SI / PI 割り込みイベント。SP は SP_STATUS の halt/broke/sig0〜2、DP は DPC_STATUS、VI は走査線/2 を添付）
- `osSpTaskYield`（音声タスクのためのグラフィックタスク中断要求）

を 4 バイト/件で記録します（上位 16 bit = 前の記録からの Count 差/16、1 VI = 781250 Count）。記録は **intro の最初の重いフレーム（0.5 VI 以上のグラフィックタスク）の完了**で始まり、
**32 KB（約 8000 件、intro 全体の約 1600 VI）** が溜まるとカートリッジの **SRAM（0x08000000）に書いて停止**します（画面が止まったら完了。intro 開始から約 27 秒後）。ゲームの CPU 時間がフレームごとに「RSP 起動 → RSP 完了 → 次の RSP 起動」として得られ、ares で同じ
パッチ ROM を走らせたログと直接比べられます。

## 必要なもの

- ビートルアドベンチャーレーシング (J) の ROM（16 MB、.z64/.n64/.v64 いずれも可）— **ROM 自体は同梱していません**。お手元のダンプから作ります。
- **拡張パック（8 MB）の本体**。ロガーは上位 4 MB（0x80700000〜）に常駐します（ゲームは上位 4 MB を使いません）。
- EverDrive 64 X シリーズ。セーブタイプを **SRAM 256K** に手動設定してください（このゲームは本来セーブ無しなので自動では選ばれません。768K でも可）。

## 手順

1. パッチ ROM を作る（Python 3）:
   ```
   python3 make_patch.py <BAR_J.z64> hook.bin bar_tasklog.z64
   ```
   ゲームコード NB8J とフック位置の命令を確認し、エントリ 52 バイトの差し替え、ROM 末尾のパディング領域（0xFF0000〜）へのロガー書き込み（ROM サイズは 16 MB のまま）、CIC チェックサム再計算を行います。
2. SD に入れて EverDrive で起動（セーブタイプ: SRAM 256K）。そのまま放置。タイトル → EA ロゴ → intro（クラッシュのデモ）が流れ、
   **intro 開始から約 27 秒で画面が止まります**（書き込み完了）。コントローラは触らなくて構いません（触っても記録には影響しません）。
3. リセットして EverDrive のメニューに戻り、セーブデータを SD に書かせます（`bar_tasklog.srm`、32 KB）。そのファイルを送ってください。
4. 解析: `python3 decode_tasklog.py bar_tasklog.srm`（`--events` で全イベント、`--csv out.csv` で表）。

## ares 側の参照

`ares_v7.srm` は同じパッチ ROM を ares（series v7）で走らせたログ、`ares_v7_frames.txt` がその解析結果です。intro の 1 フレーム（RSP 起動 → 次の RSP 起動）は
常に 2.00 または 3.01 VI（VI 同期）で、RSP 完了 1.05〜1.83 VI、完了から次の起動までの CPU 側の余り 0.23〜1.3 VI になっています。実機のログで
「RSP 完了が何 VI か」「次の起動までの余りがどれだけか」を比べれば、残差が RSP/RDP 側か CPU 側かが決まります。

## 中身

- `hook.S` — 常駐ロガー（MIPS アセンブリ、libdragon の mips64-elf-gcc でビルド）、`hook.bin` — そのバイナリ（約 1.2 KB、ROM 内 4 KB 枠）
- `make_patch.py` — パッチ生成（エントリ差し替え: ROM 0xFF0000 のブロブを CPU の非キャッシュ読み書きで 0x80700000 に複写してジャンプ。ブロブの init が元のエントリの処理（bss クリア、sp）と
  フックの書き込み（RAM 上の命令を `j`/`jal` に差し替え、キャッシュ操作）を行う）
- `decode_tasklog.py` — ログの解析（EverDrive の .srm、または エミュレータの RAM ダンプから切り出した 96 KB）

作: Nekokabu

## v2 → v3（2026-10-31）

- v2: ROM サイズを 16 MB のまま（ロガーは末尾パディング 0xFF0000）、エントリの PI DMA を CPU 複写に変更 → 実機で起動するようになりました。
- v2 の実機ログ（SRAM 768K 設定）は **先頭 32 KB だけが有効**でした（EverDrive の SRAM は 32 KB で折り返し）。そこで v3 では
  - 記録開始を「VI 番号」ではなく **「0.5 VI 以上かかったグラフィックタスクの完了」（= intro の最初のフレーム）** に変えて、実機と ares で同じ位置から記録、
  - PI/AI/SI イベントと音声タスクの load/go を記録せず（SP イベントの extra バイトの bit5..6 に直前にロードしたタスク種別を入れる）、
  - バッファを 32 KB にして一杯になったら書き込み（intro 開始から約 1600 VI = intro 全体）。セーブタイプは **SRAM 256K で十分**です。
  - トリガが掛からなかった場合も 7000 VI で書き込んで停止します。
- 画面が止まるのは intro 開始から約 27 秒後です。

**拡張パック（8 MB）が無い本体では必ず黒画面になります**（ロガーの複写先が存在しないため）。

## v4（2026-10-31）: CPU を止めて RDP だけを測る変種

`hook_idle.bin` で作った ROM（`python3 make_patch.py <ROM> hook_idle.bin bar_tasklog_idle.z64`）は、記録中、グラフィックタスクを起動した CPU が
**RSP が止まるまで SP_STATUS を読むだけのループで待ちます**（RDRAM に触らない）。スケジューラスレッドが止まるので音声タスクによる yield も起きず、
グラフィックタスクは一気に最後まで走ります（intro 中は音が途切れます。想定内です）。これで「ゲーム中の CPU の競合が無いときの RSP/RDP 時間」が
取れ、通常版との差がゲーム中の CPU 競合の実測値になります。手順・セーブタイプは同じ、画面が止まるまでの時間は少し長くなります（約 40 秒）。

ares（v7）では通常版と idle 版の差（= モデル上の CPU 競合）が重いフレームで 0.14〜0.41 VI、実機の通常版は ares の idle 版より 0.2〜0.55 VI 遅いので、
実機の idle 版が ares の idle 版と同程度なら「ゲーム中の CPU 競合がモデルより 3 割ほど大きい」ことが確定します。
`ares_v7_idle.srm` / `ares_v7_idle_frames.txt` が ares 側の idle 版ログです。

### v4b: idle 版の修正
実機では SP_STATUS への書き込みが反映されるまでに少し時間があり、直後に読んだ HALT がまだ 1 のためループが即座に抜けていました（idle 版の実機ログは
通常版と同一の結果 = 再現性の確認にはなりました）。v4b では「HALT が 0 になるのを待ってから、再び 1 になるのを待つ」に直しています。

### v4c: idle 版の識別と待ち方の変更
実機で 2 回とも通常版と同一の結果（yield も起きている）だったため、idle 版が本当に走ったか判別できるようにしました:
ヘッダの version が **4**（通常版は 3）、待ち終了時に kind 5 のエントリ（`--events` で "CPU idle wait ended"）が入ります。待ち方は
「Count で 0.01 VI 待ってから HALT が立つまで待つ」に変更。**出力 ROM のファイル名を通常版と変えてください**（例 `bar_tasklog_idle.z64`。
EverDrive のセーブファイル名も ROM 名になります）。

## v5（2026-11-19）: フレームごとの RDP のカウンタを記録

task_timing v25 の結果で、同じタスクが「ゲーム中（CPU 待機版のログ）」では「再生」より 0.02〜0.04 VI 長く、VI の表示先や AI では説明できないことが分かりました。
その差が RDP の中（描画・テクスチャロード）にあるのか、RDP がコマンドを待っている時間（= RSP 側）にあるのかを、ゲーム中に直接測ります。

- DP 割り込みの記録のたびに、その時点の **DPC_CLOCK / DPC_BUFBUSY / DPC_PIPEBUSY / DPC_TMEM**（各 24 bit）を 4 語で続けて記録します。
  ゲームはこれらを消さず、RDP を使うのはグラフィックタスクだけなので、前の DP 割り込みとの差がそのフレームのリストの値になります
  （実機の BUFBUSY = コマンドが待っているか処理中の時間、TMEM = テクスチャロードの時間）。
- 形式番号は通常版 5、CPU 待機版 6。1 フレームあたり 4 語増えるので、記録できるのは通常版で約 1170 VI（intro 開始から約 20 秒で画面が止まります）、待機版で約 1660 VI（約 28 秒）です。
  最初の場面（約 550 VI）は両方とも全部入ります。
- 手順は今までと同じです。**2 本とも**お願いします（セーブタイプ SRAM 256K、拡張パック必須）:
  ```
  python3 make_patch.py <BAR_J.z64> hook.bin      bar_tasklog5.z64        # 通常版 → bar_tasklog5.srm
  python3 make_patch.py <BAR_J.z64> hook_idle.bin bar_tasklog5_idle.z64   # CPU 待機版（音が途切れます）→ bar_tasklog5_idle.srm
  ```
  .srm は ROM と同じ名前で保存されるので、取り違えないよう 1 本ずつ実行して取り出してください。
- 解析: `python3 decode_tasklog.py xxx.srm`（フレームの行の末尾に BUFBUSY / PIPEBUSY / TMEM の増分。`--events` で各 DP 割り込みの 4 つの値）。v3 / v4 のログもそのまま読めます。
- ares はこの 3 つのカウンタを数えていないので、ares 側のログでは 0 になります（時間の列は今までと同じ）。

## v6（2026-11-23）: 「オーディオタスク終了 → グラフィックタスクの読み込み」を分けて測る

CPU 側の単体の値（命令、キャッシュ、レジスタ、SP DMA、例外、cache 命令のループ）は cpu_timing v19〜v24 で実機と合いましたが、
ゲーム中のこの区間はモデルが約 6% 長いままです。区間の中に計時点を 3 つ足して、どの部分が長いのかを直接測ります。

- 追加した記録（4 バイト / 件、形式は今までと同じ）:
  - kind 6: `__osDispatchThread`（0x800064E8。走らせるスレッドを取り出した直後。payload = スレッドのアドレスの bit 4〜15）
  - kind 7: その eret の直前（0x80006644。コンテキストの復帰が終わった時点）
  - kind 8: スケジューラが呼ぶ `osWritebackDCacheAll`（0x80004024 の jal）の前（payload 0）と後（payload 1）
- 形式番号は通常版 7、CPU 待機版 8。記録が増えるので、画面が止まるのは intro 開始から約 4 秒（通常版、約 255 VI）/ 約 6 秒（待機版、約 370 VI）です。
- 手順は今までと同じです（セーブタイプ SRAM 256K、拡張パック必須）。**待機版を優先**、できれば 2 本ともお願いします:
  ```
  python3 make_patch.py <BAR_J.z64> hook6_idle.bin bar_tasklog6_idle.z64   # CPU 待機版（音が途切れます）→ bar_tasklog6_idle.srm
  python3 make_patch.py <BAR_J.z64> hook6.bin      bar_tasklog6.z64        # 通常版 → bar_tasklog6.srm
  ```
- 解析: `python3 tools/bar_events6.py 実機.srm [モデル.srm]`（`final_v8` の直下で実行。区間ごとの tick、1 tick = CPU 2 サイクル）。
  モデル側のログは `ares_v80_log6.srm` / `ares_v80_log6_idle.srm`（series v34 = パッチ 0045 のモデル）。待機版の値（tick、実機 | モデル）:
  オーディオ終了 → dispatch 731 | 774、dispatch → eret 826 | 831、eret → osWritebackDCacheAll 2753 | 2803、osWritebackDCacheAll 3285 | 3344、戻り → osSpTaskLoad 226 | 238、osSpTaskLoad → go 1600 | 1618。
  実機のログは `hw/bar_tasklog_hw_009_v6_normal.srm` / `hw_010_v6_idle.srm`。
- `make_patch.py` は追加のフック位置の命令も確認します（v5 までの `hook.bin` もそのまま使えます）。

作: Nekokabu <nekokabu@gmail.com>
