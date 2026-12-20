#!/usr/bin/env bash
# Usage: packaging/package.sh <linux|windows|macos> <version>
# Collects the built plugin formats from build/ into dist/ as one download per OS.
set -euo pipefail

os="$1"; version="$2"
art="build/SunMaster_artefacts/Release"
stage="dist/stage"

rm -rf dist
mkdir -p "$stage"
found=0
for fmt in VST3 AU Standalone; do
  if [ -d "$art/$fmt" ]; then cp -R "$art/$fmt/." "$stage/"; found=1; fi
done
[ "$found" = 1 ] || { echo "no plugin binaries found in $art"; exit 1; }
cp "packaging/INSTALL-$os.txt" "$stage/INSTALL.txt"

case "$os" in
  linux)
    out="SunMaster-Match-$version-linux-x64.zip"
    (cd "$stage" && zip -qry "../$out" .)
    ;;
  windows)
    out="SunMaster-Match-$version-windows-x64.zip"
    (cd "$stage" && cmake -E tar cf "../$out" --format=zip -- .)
    ;;
  macos)
    out="SunMaster-Match-$version-macos-universal.dmg"
    hdiutil create -volname "SunMaster Match $version" -srcfolder "$stage" -ov -format UDZO "dist/$out"
    ;;
  *) echo "unknown os: $os"; exit 1 ;;
esac

rm -rf "$stage"
ls -la dist
