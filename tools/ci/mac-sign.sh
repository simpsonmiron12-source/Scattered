#!/bin/bash
# Signs, notarizes and staples the Scattered bundles in a folder (cloud build, macOS).
# Used only when these GitHub secrets exist:
#   MACOS_CERT_P12        base64 of your exported "Developer ID Application" + "Developer ID Installer" .p12
#   MACOS_CERT_PASSWORD   password of that .p12
#   MACOS_DEV_ID_APP      e.g.  Developer ID Application: OCR Audio LLC (TEAMID1234)
#   APPLE_ID / APPLE_TEAM_ID / APPLE_APP_PASSWORD   (app-specific password) - for notarization
set -euo pipefail
DIR="$1"

KEYCHAIN="$RUNNER_TEMP/ocr-signing.keychain-db"
KC_PASS="$(uuidgen)"
echo "$MACOS_CERT_P12" | base64 --decode > "$RUNNER_TEMP/cert.p12"
security create-keychain -p "$KC_PASS" "$KEYCHAIN"
security set-keychain-settings -lut 21600 "$KEYCHAIN"
security unlock-keychain -p "$KC_PASS" "$KEYCHAIN"
security import "$RUNNER_TEMP/cert.p12" -P "$MACOS_CERT_PASSWORD" -A -t cert -f pkcs12 -k "$KEYCHAIN"
security set-key-partition-list -S apple-tool:,apple: -k "$KC_PASS" "$KEYCHAIN" > /dev/null
security list-keychains -d user -s "$KEYCHAIN" $(security list-keychains -d user | tr -d '"')
rm -f "$RUNNER_TEMP/cert.p12"

for b in "$DIR/Scattered.vst3" "$DIR/Scattered.component" "$DIR/Scattered.app"; do
    codesign --force --deep --options runtime --timestamp --sign "$MACOS_DEV_ID_APP" "$b"
    codesign --verify --strict --verbose=2 "$b"
done

if [ -n "${APPLE_ID:-}" ]; then
    ditto -c -k --keepParent "$DIR/Scattered.vst3" "$RUNNER_TEMP/n-vst3.zip"
    ditto -c -k --keepParent "$DIR/Scattered.component" "$RUNNER_TEMP/n-au.zip"
    ditto -c -k --keepParent "$DIR/Scattered.app" "$RUNNER_TEMP/n-app.zip"
    for z in n-vst3 n-au n-app; do
        xcrun notarytool submit "$RUNNER_TEMP/$z.zip" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" \
              --password "$APPLE_APP_PASSWORD" --wait
    done
    for b in "$DIR/Scattered.vst3" "$DIR/Scattered.component" "$DIR/Scattered.app"; do xcrun stapler staple "$b"; done
fi
echo "Signed${APPLE_ID:+ and notarized} Scattered bundles in $DIR"
