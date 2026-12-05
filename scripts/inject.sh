#!/bin/bash
set -euo pipefail

DYLIB="$1"
IPA="$2"
OUT_PREFIX="${3:-FreeFire-ESP}"

[ -f "$DYLIB" ] || { echo "[-] dylib not found: $DYLIB"; exit 1; }
[ -f "$IPA" ]   || { echo "[-] ipa not found: $IPA";   exit 1; }

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
unzip -q "$IPA" -d "$WORK"
APP=$(find "$WORK/Payload" -maxdepth 1 -name '*.app' -type d | head -1)
[ -n "$APP" ] || { echo "[-] no .app inside Payload"; exit 1; }
APP_NAME=$(basename "$APP" .app)
BIN="$APP/$APP_NAME"

DYLIB_NAME=$(basename "$DYLIB")
mkdir -p "$APP/Frameworks"
cp "$DYLIB" "$APP/Frameworks/$DYLIB_NAME"
install_name_tool -id "@executable_path/Frameworks/$DYLIB_NAME" "$APP/Frameworks/$DYLIB_NAME" 2>/dev/null || true

python3 - "$BIN" "$DYLIB_NAME" <<'PY'
import sys, lief
bin_path, name = sys.argv[1], sys.argv[2]
target = "@executable_path/Frameworks/" + name
b = lief.parse(bin_path)
for lib in b.libraries:
    if lib == target:
        sys.exit(0)
b.add_library(target)
b.write(bin_path)
PY

UNSIGNED="$OUT_PREFIX-unsigned.ipa"
(cd "$WORK" && zip -qr9 "$OLDPWD/$UNSIGNED" Payload)
echo "[+] unsigned IPA: $UNSIGNED"

if [ -n "${P12_BASE64:-}" ] && [ -n "${MOBILEPROVISION_BASE64:-}" ]; then
    echo "$P12_BASE64"             | base64 -d > "$WORK/cert.p12"
    echo "$MOBILEPROVISION_BASE64" | base64 -d > "$WORK/app.mobileprovision"
    cp "$WORK/app.mobileprovision" "$APP/embedded.mobileprovision"
    zsign -k "$WORK/cert.p12" -p "${P12_PASSWORD:-}" -m "$WORK/app.mobileprovision" \
          -o "$OUT_PREFIX-signed.ipa" "$UNSIGNED"
    echo "[+] signed IPA: $OUT_PREFIX-signed.ipa"
fi
