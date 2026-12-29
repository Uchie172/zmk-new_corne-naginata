#!/bin/bash
set -eu
cd "$(dirname "$0")"
out="${1:-$PWD/build}"
app="$out/Sadie Companion.app"
mkdir -p "$app/Contents/MacOS"
swiftc -module-cache-path "$out/build/swift-cache" -target "$(uname -m)-apple-macosx13.0" -O Studio.swift Host.swift InputMode.swift Bluetooth.swift main.swift -o "$app/Contents/MacOS/SadieCompanion"
cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>com.uchie.sadie.companion</string>
<key>CFBundleExecutable</key><string>SadieCompanion</string>
<key>CFBundleName</key><string>Sadie Companion</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.5.0</string>
<key>CFBundleVersion</key><string>5</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
<key>NSBluetoothAlwaysUsageDescription</key><string>Eyelash Corne の nice!view にMacの日付・時刻・入力モード・音量・アプリ名・ホスト名を同期します。</string>
<key>LSUIElement</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$app"
codesign --verify --strict "$app"
