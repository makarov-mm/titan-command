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
# Resources are sealed by the outer signature. Sign only the staged copy
# first, and check its signature explicitly even when verifying the app.
audio="$resources/assets/lib"
codec="$audio/libvorbisfile.dylib"
if [[ ! -s "$codec" || ! -s "$audio/LICENSE.txt" ]]; then
    echo "Missing Vorbis library or license in $audio" >&2
    exit 1
fi
architectures=$(lipo -archs "$game")
for arch in $architectures; do
    lipo "$codec" -verify_arch "$arch"
done
chmod u+w "$codec"
codesign --force --sign - --timestamp=none "$codec"
codesign --verify --strict "$codec"
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict --deep "$app"
ditto -c -k --keepParent "$app" "$stage/$archive"
# Verify the delivered files before replacing the previous archive.
ditto -x -k "$stage/$archive" "$stage/verify"
unpacked="$stage/verify/$name.app"
cmp "$audio/LICENSE.txt" "$unpacked/Contents/Resources/assets/lib/LICENSE.txt"
codesign --verify --strict "$unpacked/Contents/Resources/assets/lib/libvorbisfile.dylib"
codesign --verify --strict --deep "$unpacked"
mv -f "$stage/$archive" "$PWD/$archive"
echo "Created $PWD/$archive"
