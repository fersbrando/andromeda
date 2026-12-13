#!/usr/bin/env bash
# Descarga la distribución "minimal" de CEF para Linux x64 en third_party/cef.
# Uso: scripts/fetch_cef.sh [versión]   (por defecto, la versión fijada abajo)
set -euo pipefail

CEF_VERSION="${1:-158.0.7+g8900448+chromium-158.0.8127.108}"
PLATFORM="linux64"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$ROOT/third_party/cef"
NAME="cef_binary_${CEF_VERSION}_${PLATFORM}_minimal"
URL="https://cef-builds.spotifycdn.com/$(python3 -c 'import sys,urllib.parse;print(urllib.parse.quote(sys.argv[1]))' "$NAME.tar.bz2")"

if [[ -f "$DEST/include/cef_version.h" ]] && grep -q "\"$CEF_VERSION\"" "$DEST/include/cef_version.h"; then
  echo "CEF $CEF_VERSION ya está en $DEST"
  exit 0
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
echo "Descargando $NAME…"
curl -fL --progress-bar "$URL" -o "$TMP/cef.tar.bz2"
echo "Extrayendo…"
tar -xjf "$TMP/cef.tar.bz2" -C "$TMP"
rm -rf "$DEST"
mkdir -p "$(dirname "$DEST")"
mv "$TMP/$NAME" "$DEST"
echo "Listo: $DEST"
