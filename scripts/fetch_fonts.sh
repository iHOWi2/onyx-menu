#!/usr/bin/env bash
# Downloads Inter (SIL OFL) into the APK assets.
# Without it the app still runs and falls back to the system font.
set -euo pipefail
cd "$(dirname "$0")/.."

out=app/src/main/assets/fonts
mkdir -p "$out"
if [ -f "$out/Inter-Medium.ttf" ] && [ -f "$out/Inter-SemiBold.ttf" ]; then
    echo "fonts: already present"
    exit 0
fi

tmp=$(mktemp -d)
curl -fsSL --retry 3 -o "$tmp/inter.zip" https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip
unzip -jo -q "$tmp/inter.zip" "extras/ttf/Inter-Medium.ttf" "extras/ttf/Inter-SemiBold.ttf" -d "$out"
rm -rf "$tmp"
ls -l "$out"
