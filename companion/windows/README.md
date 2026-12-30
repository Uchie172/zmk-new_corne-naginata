# Sadie Companion for Windows v0.1.0

Windows x64 用 USB 時計同期ツールです。.NET ランタイムを同梱しているため、インストールは不要です。テスト用の未署名ビルドです。

1. Windows の日時とタイムゾーンを確認します。ZMK Studio と他の Companion は閉じてください。
2. Sadie の左側をデータ通信対応 USB ケーブルでつなぎ、出力先を USB にします。右側も電源を入れ、通常の英数レイヤーに戻します。前回の Windows Browse / Media 版 FW なら書き換え不要です。
3. ZIP を展開して SadieCompanion.exe を起動します。黒い画面に「COM番号 同期成功 日付 時刻」が出たら右側の nice!view で日付・曜日・時刻を確認します。成功は左側 FW からの受信確認を意味します。
4. 最小化したまま使えます。約1分ごとに同期し、USB の抜き差し後も自動で再試行します。終了は Ctrl+C。自動起動登録は行いません。

## 接続できないとき

- 接続待ちが続く場合はデバイスマネージャーの「ポート (COM と LPT)」で左側の抜き差しに合わせて USB シリアルデバイスが増減するか確認してください。USB ハードウェア ID は VID_1D50、PID_615E が対象です。
- 再試行待ちの場合は COM ポートを使うツールを終了し、出力先が USB か確認してください。複数の対応機器を接続した場合は1台に絞ってください。
- 同期成功でも日時が見えない場合は左右の接続を確認し、全画面ガイドを閉じてください。
- この版は sadie_view の v7 ステータスに日時だけを入れます。IME・アプリ・音量・楽曲情報は未設定に戻ります。Bluetooth 接続は未対応です。

## 開発者向けビルド

.NET 8 SDK を使用し、このディレクトリで実行します。

```sh
dotnet publish -c Release -r win-x64 --self-contained -p:RuntimeFrameworkVersion=8.0.34 -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true
```
