#!/bin/bash
# Called by the mac_app target from the build directory.
set -euo pipefail
game=$1
version=$2
icon=$3
archive=$4
shift 4
name="Titan Command"
identifier=game.titancommand.desktop
lan="<key>NSLocalNetworkUsageDescription</key><string>Discover, host and join Titan Command matches on the local network.</string>"
if [[ ${TC_DEMO_EDITION:-0} == 1 ]]; then
    name="Titan Command Demo"
    identifier=game.titancommand.desktop.demo
    lan=""
fi
bin=$(dirname "$game")
stage=$(mktemp -d "$PWD/package.XXXXXX")
trap 'rm -rf "$stage"' EXIT
app="$stage/$name.app"
resources="$app/Contents/Resources"
mkdir -p "$app/Contents/MacOS" "$resources"
cp "$game" "$app/Contents/MacOS/TitanCommand"
for file in "$@"; do
    mkdir -p "$(dirname "$resources/$file")"
    cp "$bin/$file" "$resources/$file"
done
sips -s format icns "$icon" --out "$resources/TitanCommand.icns" >/dev/null
cat >"$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>$name</string>
    <key>CFBundleIdentifier</key><string>$identifier</string>
    <key>CFBundleVersion</key><string>$version</string>
    <key>CFBundleShortVersionString</key><string>$version</string>
    <key>CFBundleExecutable</key><string>TitanCommand</string>
    <key>CFBundleIconFile</key><string>TitanCommand.icns</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>NSHighResolutionCapable</key><true/>
    $lan
</dict>
</plist>
PLIST
plutil -lint "$app/Contents/Info.plist"
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict "$app"
ditto -c -k --keepParent "$app" "$stage/$archive"
mv -f "$stage/$archive" "$PWD/$archive"
echo "Created $PWD/$archive"
