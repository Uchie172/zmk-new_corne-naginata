# Sadie Windows — Browse / Media

ZIPを展開し、左右それぞれのブートローダーに対応する left / right の UF2 を書き込みます。Windows Companion は不要です。Windows の英数レイヤーから同時押しで入り、左上の Option キーで戻ります。対象アプリを手前にして、まずは US 配列、IME オフで試してください。JIS 配列では速度変更などの記号キーが異なる場合があります。

## A＋Z　Browse

|キー|操作|
|---|---|
|A / S|左 / 右のタブへ（Ctrl＋PageUp / PageDown）|
|F|現在のタブを閉じる|
|V|タブ検索（Ctrl＋Shift＋A）|
|Q / W|YouTube の再生速度を下げる / 上げる|
||Space。動画やページのフォーカスに応じて再生切替やスクロール|
|ダイヤル回転 / 押下|音量 / ミュート|
|R / T / G|以下の拡張で簡易リーダー / 日本語翻訳 / あとで読む|

[Chrome の操作](https://support.google.com/chrome/answer/2391819?hl=ja)を優先しています。[Firefox の操作](https://support.mozilla.org/en-US/kb/keyboard-shortcuts-perform-firefox-tasks-quickly)では V のタブ検索は159以降が対象です。旧版ではアドオン管理が開く場合があります。

### Sadie Browse（R・T・G を使う場合のみ）

- Chrome は展開した Chrome フォルダーを残し、chrome://extensions でデベロッパーモードを有効にして「パッケージ化されていない拡張機能を読み込む」でそのフォルダーを選択します。
- Firefox は about:debugging#/runtime/this-firefox で「一時的なアドオンを読み込む」から Firefox 内の manifest.json を選択します。未署名のテスト版なので再起動後に再読み込みが必要です。
- Chrome は chrome://extensions/shortcuts、Firefox はアドオンマネージャーの歯車から拡張機能のショートカットを確認します。競合や未割り当てがあれば以下に合わせてください。

|キー|拡張のショートカット|動作|
|---|---|---|
|R|Ctrl＋Shift＋7|記事本文をテキストで表示。再度 R または Esc で終了|
|T|Ctrl＋Shift＋8|確認後にページの URL（クエリを含み、# 以降を除く）を Google 翻訳に渡し、新しいタブで日本語訳を開く。社内ページや秘密情報を含む URL ではキャンセルしてください|
|G|Ctrl＋Shift＋9|ブックマークの Sadie Read Later に保存。保存済みの場合も重複登録せずタブを閉じます。固定タブは残します|

この拡張は操作対象のタブへのアクセス、スクリプト実行、ブックマークの読み書き権限を使います。通常の HTTP / HTTPS ページ向けです。プライベートウィンドウやブラウザが拡張の実行を制限するページは対象外です。

## S＋X　Media（VLC）

[VLC 3.x の標準ホットキー](https://github.com/videolan/vlc/blob/3.0.x/src/libvlc-module.c)を想定しています。カスタマイズ済みの場合は VLC 側の設定が優先されます。

|キー|操作|
|---|---|
|ダイヤル左 / 右|10秒戻る / 進む（Alt＋← / →）|
|ダイヤル押下 / |再生・一時停止|
|A / S|前 / 次の項目|
|E|音声トラック切替|
|R / T|字幕トラック切替 / 字幕の表示切替|
|D / F / G|コマ送り / 全画面 / 再生位置表示|
|C / V / B|標準速度 / 減速 / 加速|
|スティック上下 / 左右|前後のチャプター / 10秒シーク|
|右親指の内側から順に|音量上げ / 音量下げ / ミュート|
