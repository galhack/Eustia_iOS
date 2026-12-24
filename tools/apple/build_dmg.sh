#!/bin/sh
# Package the already-built Mac Catalyst app as a compressed drag-to-install DMG.
#
#   tools/apple/build_mac.sh && tools/apple/build_dmg.sh
#
# Result: build/Eustia-mac.dmg (Eustia.app + an Applications shortcut).
# The app is ad-hoc signed and not notarised, like Eustia-mac.zip.
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
APP="$ROOT/build/Eustia-mac.app"
DMG="$ROOT/build/Eustia-mac.dmg"
if [ ! -d "$APP" ]; then
	echo "missing $APP; run tools/apple/build_mac.sh first" >&2
	exit 1
fi
STAGE="$(mktemp -d "${TMPDIR:-/tmp}/eustia-dmg.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT
ditto "$APP" "$STAGE/Eustia.app"
ln -s /Applications "$STAGE/Applications"
rm -f "$DMG"
hdiutil create -quiet -volname "Eustia" -srcfolder "$STAGE" -ov -format UDZO "$DMG"
echo "wrote ${DMG#$ROOT/}"
