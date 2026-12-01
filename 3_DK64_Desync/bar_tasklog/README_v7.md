# bar_tasklog v7（イントロ後半の場面用）

作成: Nekokabu <nekokabu@gmail.com>

## 目的
ビートルアドベンチャーレーシング (J) のイントロの場面 3〜6 で、ゲーム内のタスクの時刻を実機で記録する。これまでのロガーは場面 1・2 と場面 3 の冒頭までしか記録できなかった。モデルのフレーム数が足りないのは場面 2〜4 と 6 なので、その場面の実機データが必要になった。

## 内容
これまでのロガー（v3 と同じ記録内容）に、記録の開始を遅らせる機能を付けた。バッファ（32 KiB）には約 1600 VI = 2 場面分が入る。

| ファイル | 記録の開始 | 入る範囲 |
|---|---|---|
| `hook7_s3.bin` | イントロ開始の 1330 VI 後 | 場面 3、場面 4 |
| `hook7_s5.bin` | イントロ開始の 2915 VI 後 | 場面 5、場面 6 の約 7 割 |

ゲームのデータは含まない。`make_patch.py` がお手元の ROM に組み込む。

## 使い方
1. パッチ ROM を作る（ROM は .z64 / .v64 / .n64 のどれでもよい）。

       python3 make_patch.py <BAR_J の ROM> hook7_s3.bin bar_tasklog7_s3.z64
       python3 make_patch.py <BAR_J の ROM> hook7_s5.bin bar_tasklog7_s5.z64

2. SD に入れて EverDrive で起動する（セーブタイプ: SRAM 256K、NTSC、拡張パック必須）。これまでのロガーと同じく、何も押さずに放置する。記録が終わると**画面が止まる**（書き込み完了）。止まるのは、`s3` がイントロ開始の約 50 秒後、`s5` が約 75 秒後。
3. リセットして EverDrive のメニューに戻り、セーブデータを SD に書かせる。`bar_tasklog7_s3.srm` と `bar_tasklog7_s5.srm`（各 32 KB）を送ってください。

確認: `python3 decode_tasklog.py bar_tasklog7_s3.srm | head -3` の 1 行目が `format v3, start at VI #…`、2 行目が 700〜800 フレーム前後なら記録できている。

## 参考（モデル、パッチ 0068）
- s3: 場面 3 が 398 フレーム、場面 4 が 356 フレーム（実機の動画では 409 / 367）。
- s5: 場面 5 が 344 フレーム（実機 347）、場面 6 は記録範囲内で 335 フレーム。

## ビルド（参考）
    mips64-elf-gcc -c -x assembler-with-cpp -march=vr4300 -mabi=32 -G0 -DCOMPACT -DDELAY_VI=1330 hook.S -o h.o
    mips64-elf-ld -Ttext 0x80700000 -e _start h.o -o h.elf
    mips64-elf-objcopy -O binary -j .text h.elf hook7_s3.bin

`-DCOMPACT` と `-DDELAY_VI` を付けなければ、これまでの `hook6.bin` と同じバイナリになる。

## 出典
- 自前のコード。libdragon のツールチェーン: https://github.com/DragonMinded/libdragon （Unlicense）。
