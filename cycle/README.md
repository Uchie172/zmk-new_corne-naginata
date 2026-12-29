# Cycle + nice!view v0.5 — Universal v8.1

Mac NAV と Windows NAV に独立した Cycle を割り当てます。通常時の音量と NAV + M は従来どおりです。

## 左の nice!view とエンコーダー

Mac / Windows の FN（右親指の Backspace 長押し）を保持してエンコーダーを押すと、中央の Bluetooth 表示が MENU に変わります。FN は確定まで保持してください。

1. 回転で DIAL または BT を選び、押して開きます。初期選択は DIAL です。
2. 回転で候補を選びます。ここで FN を離すとキャンセルします。
3. 押して SET が出たら FN を離します。通常の表示に戻ります。

DIAL は通常レイヤーでの回転を変更します。VOL は音量、PAGE はページ送り、ZOOM は Mac の Command または Windows の Ctrl と +/-、TRACK は次曲・前曲です。初期値は VOL、左右の OS で共通、再起動で VOL に戻ります。通常時の押し込みはミュートのままです。薙刀式や NUM、NAV、メニューを開く前の FN は各レイヤー固有の回転操作を維持します。

BT 1〜5 は ZMK のプロファイル 0〜4 です。ONLINE は接続中、PAIRED は登録済み、EMPTY は未登録です。SET はプロファイルの選択を表し、接続完了を保証しません。USB / BLE の出力先は変更しません。動作確認は現在の番号のまま確定するか、候補を回して FN を離すところから始めてください。

## 右の nice!view と左右同期

v0.5 は左右とも更新します。右側の下部に回転機能を反転表示します。下の4本のバーは左から VOL、PAGE、ZOOM、TRACK です。通常時は BASE、レイヤーで別の機能に切り替わると下段に通常時の機能名を表示します。同じ機能なら BASE のままです。

| 状態 | 反転表示 |
|---|---|
| 通常 | VOL / PAGE / ZOOM / TRACK |
| NUM・薙刀式 NUM | ZOOM |
| NAV | TILE |
| FN・メニュー操作中 | PAGE / MENU |
| 薙刀式 | SPACE |
| Browse・Media・Settings | VOL / ARROW / RGB |
| 未接続・同期待ち | OFF / SYNC |

左は35ms以内の変化をまとめ、通常時の選択と現在の回転機能を2バイトで通知します（ds1）。右は接続後750msで未同期なら問い合わせ（dq1）、2秒間隔で最大5回再試行します。応答待ちの間に状態を受け取ったら問い合わせは不要です。通常時の定期通信はありません。レイヤーを追加するときは dial_state.h の対応表も更新してください。

実機では DIAL を TRACK に確定し、FN を離して TRACK、NUM で ZOOM、NAV で TILE、解放で TRACK を確認します。右だけ再起動して TRACK に戻るかも確認してください。左を再起動したときは VOL に戻ります。

## macOS の準備

「システム設定」→「キーボード」→「キーボードショートカット」→「アプリケーションショートカット」で「＋」を押します。
「すべてのアプリケーション」を選び、①〜④のメニュータイトルを1行ずつ追加します。キーは Control、Option、Command を押しながら上段の数字を押します。

| 配置 | メニュータイトル | キー |
|---|---|---|
| 左右 | `ウインドウ->移動とサイズ変更->左と右` | ⌃⌥⌘1 |
| 上下 | `ウインドウ->移動とサイズ変更->上と下` | ⌃⌥⌘2 |
| 左1＋右2 | `ウインドウ->移動とサイズ変更->左と4分割` | ⌃⌥⌘3 |
| 左2＋右1 | `ウインドウ->移動とサイズ変更->右と4分割` | ⌃⌥⌘4 |

4分割は保留中です。Mac NAV を保持したままエンコーダーを押すと、200ms 未満で「画面全体に表示」（⌃⌥⌘.）、200ms 以上で「中央に配置」（⌃⌥⌘L）を送ります。Mac の「キーボードショートカット」→「ウインドウ」→「一般」で両方の割り当てを確認してください。

[Apple の設定手順](https://support.apple.com/ja-jp/guide/mac-help/mchlp2271/mac)

## 実機テスト

同一デスクトップでサイズ変更可能なウインドウを4枚開き、まず内蔵キーボードで4種類を試します。
反応しない場合は対象アプリのメニュー名とキー競合を確認してください。

- Mac NAV を保持して時計回りに5ステップで 1→2→3→4→1、続けて逆に2ステップで 4→3。
- NAV を離して再度保持し、最初の時計回りで 1、最初の逆回りで 4。1ステップごとに即時実行します。
- Mac NAV で小さなウインドウの長押し中央配置と短押し最大化を確認します。
- NUM を保持して拡大後に押し込むと、Mac は ⌘0、Windows は Ctrl+0 を送ります。復帰する倍率はアプリの設定によります。
- Windows NAV は Win+Z の後に 250ms 待ち、候補 1〜3 を循環します。候補内容は Windows 側で変わります。

## 実装

各 uchie,behavior-cycle は候補、カーソル、押下中のキーを個別に保持します。
引数 0 は順方向、1 は逆方向です。reset-layers の対象レイヤーに出入りするとカーソルを初期化します。
押下中のキーは解放まで保持します。配置処理は macOS が行い、キーボード側では成否を取得しません。

リポジトリ直下で循環の単体テストを実行できます。

```sh
mkdir -p build
cc -std=c11 -Wall -Werror cycle/test_cursor.c -o build/test_cursor
./build/test_cursor
cc -std=c11 -Wall -Wextra -Werror cycle/test_menu.c -o build/test_menu
./build/test_menu
cc -std=c11 -Wall -Werror cycle/test_dial_state.c -o build/test_dial_state
./build/test_dial_state
```
