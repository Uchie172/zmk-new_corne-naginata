# zmk-naginata-universal 0.2.0 · Standalone

ZMKの薙刀式入力、修飾中のQWERTY、4種類の編集操作を1つのモジュールで扱う実機評価版です。
[eswai/zmk-naginata](https://github.com/eswai/zmk-naginata) の
`c9db0343a1885f5b8b1e72de88e15b01930d2b85` を元にしています。MIT、著作権表記は LICENSE および各ソースを参照してください。

## 配列を変更する

現在は Sadie に同梱しています。入力エンジンと配列はこのフォルダだけで独立した Zephyr モジュールとして使用できます。Sadie の表示、RGB、Mac アプリとの接続は親リポジトリ側にあります。

[layouts/sadie](layouts/sadie) の YAML を編集し、Python 3.10 以上と PyYAML のある環境で **Sadie リポジトリ直下** から生成します。

```sh
python3 zmk-naginata-universal/tools/generate.py --sync .
python3 zmk-naginata-universal/tools/generate.py --sync . --check
```

変更した YAML と生成物を一緒にコミットしてください。GitHub Actions が左右のファームウェアをビルドします。Mac 版は `bash companion/build.sh` でビルドできます。アプリの出力先は `companion/build/Sadie Companion.app` です。編集ガイドを変更した場合はアプリと左右のファームウェアを合わせて更新してください。実行中の YAML 編集や Studio のキー移動には追従しません。

| ファイル | 内容 |
|---|---|
| kana.yaml | 単打。W の出力を変える例は `W: "te"` |
| shift.yaml | Space 先押し。ここでは Space を省略 |
| dakuon.yaml | 濁音・半濁音 |
| youon.yaml | 小書き・拗音・外来音 |
| symbols.yaml | ON/OFF、改行。句読点は shift.yaml |
| edit.yaml | 4モードのキー、タイトル、Mac 用 color と LED 用 rgb |
| actions.yaml | 各編集動作の日本語名、nice!view 短縮名、任意の 11×9 ドット画像 |
| legends.yaml | ローマ字に対応する表示用のかな。未登録なら入力列をそのまま表示 |
| universal.yaml | 左右共通の Ctrl・Shift・Alt・GUI の一時 QWERTY 化 |
| settings.yaml | 同時押し時間、ガイド表示待ち、括弧と IME 設定 |

`+` は順不同、`SPACE>` は先押し。最大3キーです。出力は5文字以内の英数、空白、マイナス、カンマ、ピリオド、スラッシュ、制御文字、または `@LEFT` など既存アクションを指定できます。設定は C の配列に変換され、打鍵時に YAML の読み込みは発生しません。

例として edit.yaml の DF の `Y: HOME` を `Y: COPY` に変更すると、入力はコピー、nice!view は Copy、Mac は「コピー」に変わります。JK にドット画像のない動作を割り当てた場合、JK 全体が一覧表示になります。JK＋E は既定の「でぃ」と競合します。SEMI は L の右隣、SLASH はピリオドの右隣です。編集の先押し4組、操作する手、物理キーの位置と各アクションの送信処理は固定です。

モジュール単体で生成物を確認する場合は、このディレクトリから次を実行します。任意の配列の試作には `python3 tools/generate.py --layout 配列ディレクトリ --out 出力ディレクトリ` を使えます。

```sh
python3 tools/generate.py --check
python3 -B tests/layout.py
ZMK_APP=/path/to/zmk/app sh tests/run.sh
```

テストは安定版の既定配列を基準にしています。意図的に既定配列を変更すると比較テストに差が出ます。他の ZMK ボードでは CMake が辞書を生成し、動作設定にはボードの Kconfig が使われます。Sadie と同じ動作設定も使う場合は生成した sadie.conf を追加設定として読み込んでください。

## Sadieで試す

1. 今回のUF2を対応する側に書き込みます。以前の設定を消す操作は不要です。
2. SettingsでMacまたはWindowsを選択し、US配列・ローマ字入力の日本語IMEにします。Macは標準日本語入力、WindowsはGoogle日本語入力を想定しています。
3. メモなどの空の文書で、通常打鍵、Space先押し、濁音を確認します。左Shiftを押しながらAIと打ち、Shiftを離して薙刀式に戻れるか確認します。大文字や全角・半角はIME設定にも依存します。
4. 文字を選択してCVを押し、1秒待ってからHでコピーします。CVを離さずOで貼り付けます。JKを押したままFを押して括弧を確認し、JKを離して文字を入力します。
5. Shift＋Cmd／Ctrlで先に修飾キーを1つ離す場合と、文字キーを先に離す場合を確認します。左ShiftのダブルタップはSadieのCaps Lockです。NUMの親指Shiftと薙刀式のSpace先押しは別の操作です。

**最初にメッセージ送信欄で試さないでください。** Sadie用設定は従来どおりペア末尾にEnterを送ります。自動確定のIMEでは改行や送信になる場合があります。キーボード単独では未確定文字列の有無を判別できません。通常のモジュール設定ではこの確定処理はオフです。

## 編集ガイド

両方の先押しキーを押したまま、表のキーを1つずつ押します。先押し2キーは逆順でも構いません。3キー目を80ms以内に押す制限はありません。2キーだけで離すと通常の文字として扱います。

[全配列と編集操作の一覧](generated/KEYMAP.md)

JKの割当はSadie版です。JK＋F/W/S/Xはペア入力時に左矢印を1回送り、括弧の内側へ移動します。NUMの単独括弧は変更していません。再変換、範囲選択、行編集はアプリとIMEにより動作が異なります。M＋カンマのC/V/Bは明示的に改行します。

## 文字入力の範囲

Ishizuki、WinCompose、クリップボード、Companionの常駐は不要です。日本語IMEを通じてキー列を送るため、Unicodeの直接入力と同一の結果は保証できません。

- Macの…はOption＋セミコロン、【】はOption＋9/0を使います。Windowsの…は z.、二重かぎは z[ と z]、隅付き括弧は **Google日本語入力のローマ字テーブルに zx → 【、zc → 】** を登録して使います。未登録時は意図した記号になりません。
- M＋カンマのA/Zは既定で << と >>、Tは未確定の「まる」、Wの乗算記号は * で代用します。JK＋ZはMacでOption＋Shift＋マイナスを2回、Windowsでマイナスを2回送ります。
- 任意のローマ字テーブルを使えるIMEでは、za → 《、zb → 》、zo → ○、zm → ×、zd → ― を登録し、CONFIG_NAGINATA_ROMAJI_SYMBOLS=y でこれらの出力に切り替えられます。両OS共通のビルド設定です。試験版UF2では無効です。

## 他のZMKキーボードへの導入

元の zmk-naginata と同時に組み込まないでください。westのモジュールまたは ZMK_EXTRA_MODULES にこのディレクトリを指定し、キー定義を読み込みます。分割式では中央側が判定を行います。

```dts
#include <behaviors.dtsi>
#include <dt-bindings/zmk/keys.h>
#include <behaviors/naginata.dtsi>
```

薙刀式レイヤーの bindings の抜粋です。レイヤー切替と日本語IMEのオン・オフは各キーボードで設定します。

```dts
&ng Q &ng W &ng E &ng R &ng T    &ng Y &ng U &ng I     &ng O   &ng P
&ng A &ng S &ng D &ng F &ng G    &ng H &ng J &ng K     &ng L   &ng SEMI
&ng Z &ng X &ng C &ng V &ng B    &ng N &ng M &ng COMMA &ng DOT &ng SLASH
&ng LCTRL &ng LGUI &ng LSHIFT    &ng SPACE &ng ENTER &ng LALT
```

- 修飾中は &ng の引数に対応するキーを押し、同じキーを離します。専用レイヤーは不要です。修飾を離しても既に押した文字キーの解除まで追跡します。同じ文字の &ng を複数位置で同時に押す構成は対象外です。
- 修飾には &ng LSHIFT 等を推奨します。通常かなの保留を修飾前に処理し、未使用の編集先押しは取り消します。&kp 修飾も明示的な修飾ビットで検知しますが、修飾後に未確定かなが残る場合はショートカット誤発動防止のため破棄します。暗黙修飾は対象外です。
- &ng F15 はWindows、&ng F16 はMac、&ng F17 は上流互換のLinux選択です。Linuxでの記号入力は評価対象外です。&kp F17 の音声入力とは異なります。
- 編集キーに重なるZMKコンボは除いてください。Sadieの例では既存の表示・Studioとの互換用にレイヤー番号13/19を残し、Universalの入力判定には使いません。Windows親指の特別な操作はSadie側に残ります。

| Kconfig | 既定値 | 意味 |
|---|---|---|
| CONFIG_NAGINATA_UNIVERSAL_MODS | 0xff | 左右のCtrl、Shift、Alt、GUI。0xddでShiftを除外、0で無効 |
| CONFIG_NAGINATA_MIN_OVERLAP_MS | 50 | 通常の文字キーの重なり判定 |
| CONFIG_NAGINATA_PAIR_BRACKETS | y | JKのペア入力。nで開き側のみ |
| CONFIG_NAGINATA_CONFIRM_PAIRS | n | ペアと改行編集で閉じ括弧をEnterで確定。Sadieの例はy |
| CONFIG_NAGINATA_ROMAJI_SYMBOLS | n | 上記の拡張ローマ字テーブルを使用 |

## 検証と再ビルド

モジュールのルートで `ZMK_APP=/path/to/zmk/app tests/run.sh`。ZMKの実キー定義とモジュール本体をコンパイルし、ZephyrのタイマーとHIDイベント送信をテスト用に置き換えます。テスト対象はキー列と内部状態です。USB/BLEの実機タイミング、IME変換結果、アプリの動作までは検証しません。

## 編集ガイド（Sadie 0.2.0）

薙刀式で DF（右・シアン）、CV（右・緑）、JK（左・紫）、M＋カンマ（左・オレンジ）を120ms保持すると、操作する側のnice!viewとRGBが切り替わります。JKは記号グリッドです。片方を離すと戻ります。入力には待ち時間を追加していません。Macでの表示にはSadie Companion 0.9.6以降でオーバーレイをAUTOまたはPINにしてください。

モジュール単体では弱定義の naginata_edit_changed(uint8_t mode) を上書きできます。0は解除、1〜4は上記の順です。入力ロック内で呼ばれるため、描画や通信をワークキューに移してください。
