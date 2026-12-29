# Cycle 動作確認版

Universal v8.1 の Mac NAV と Windows NAV でエンコーダーの Space / Shift+Space を置き換えます。
通常レイヤーの音量と NAV + M は従来どおりです。

## 実機テスト

英数入力でテキストエディタを開き、Mac と Windows の各レイヤーで試します。

1. NAV を保持し、時計回りに4ステップ回すと `abca` が入力されます。
2. NAV を保持したまま反時計回りに2ステップ戻すと `cb` が続きます。
3. NAV を離して再度保持し、時計回りに1ステップ回すと `a` から始まります。
4. NAV を離して再度保持し、反時計回りに1ステップ回すと `c` から始まります。
5. NAV を離し、通常の音量操作に戻ることを確認します。

## 実装

設定リポジトリの zephyr/module.yml から Central 側で behavior_cycle.c を組み込みます。
nav_cycle の bindings が候補一覧です。引数 0 は順方向、1 は逆方向です。
reset-layers のレイヤーが有効・無効になると選択位置を初期化します。
エンコーダーの押下・解放が直列に処理される単一インスタンス用です。
ウィンドウ操作はまだ割り当てていません。

リポジトリ直下でカーソルの単体テストを実行できます。

```sh
mkdir -p build
cc -std=c11 -Wall -Werror cycle/test_cursor.c -o build/test_cursor
./build/test_cursor
```
