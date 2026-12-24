#!/bin/sh
# Run the launcher save-scanner regression checks without a simulator or
# game data.  Only Foundation and the Swift compiler from Xcode are needed.
set -eu
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/eustia-save-store.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT
xcrun swiftc "$ROOT/app/Sources/App/SaveStore.swift" \
	"$ROOT/tools/apple/tests/SaveStoreTests.swift" \
	-o "$TMP/save-store-tests"
"$TMP/save-store-tests"
