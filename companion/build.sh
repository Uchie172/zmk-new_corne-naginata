#!/bin/bash
set -eu
cd "$(dirname "$0")"
out="${1:-$PWD/build}"
app="$out/Sadie Companion.app"
mkdir -p "$app/Contents/MacOS"
swiftc -module-cache-path "$out/build/swift-cache" -target "$(uname -m)-apple-macosx13.0" -O Studio.swift Host.swift InputMode.swift Bluetooth.swift Overlay.swift main.swift -o "$app/Contents/MacOS/SadieCompanion"
mkdir -p "$app/Contents/Resources"
cp mockup/Sadie-Overlay.html Overlay.js OverlayReference.json "$app/Contents/Resources/"
module="${NAGINATA_MODULE:-../zmk-naginata-universal}"
if [[ -f "$module/tools/generate.py" ]]; then
  python="${PYTHON:-../../.venv/bin/python}"
  [[ -x "$python" ]] || python=python3
  "$python" "$module/tools/generate.py" --layout "${NAGINATA_LAYOUT:-$module/layouts/sadie}" --out "$out/layout"
  cp "$out/layout/OverlayLayout.js" "$app/Contents/Resources/"
else
  cp OverlayLayout.js "$app/Contents/Resources/"
fi
cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>com.uchie.sadie.companion</string>
<key>CFBundleExecutable</key><string>SadieCompanion</string>
<key>CFBundleName</key><string>Sadie Companion</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.9.6</string>
<key>CFBundleVersion</key><string>18</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
<key>NSAppleEventsUsageDescription</key><string>Apple Musicの再生状態・曲名・アーティストをnice!viewに表示します。</string>
<key>NSBluetoothAlwaysUsageDescription</key><string>Eyelash Corne の nice!view にMacの日付・時刻・入力モード・音量・アプリ名・曲情報を同期します。</string>
<key>LSUIElement</key><true/>
</dict></plist>
PLIST
codesign --force --sign - "$app"
codesign --verify --strict "$app"
