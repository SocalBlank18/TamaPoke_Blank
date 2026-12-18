#!/bin/bash
# Builds the firmware exactly as the web installer ships it, and refreshes
# web/firmware/ and web/manifest.json in the working copy. GitHub runs it on
# every push to main (.github/workflows/web-installer.yml); it runs the same on
# a Mac or Linux box with arduino-cli, python3 and git on the PATH.
#
# Everything is PINNED, so a build today and a build next year come from the
# same compiler and libraries. To move one, change it here and nowhere else.
# These are the versions the published 3.11 firmware was built with.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"

CORE_VERSION=3.3.11
CORE_URL=https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
# folder name : repository : tag
LIBS=(
  "GFX_Library_for_Arduino:moononournation/Arduino_GFX:v1.6.7"
  "SensorLib:lewisxhe/SensorLib:v0.4.1"
  "XPowersLib:lewisxhe/XPowersLib:v0.3.3"
)
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"

# arduino-cli insists the sketch folder is named after the .ino
SKETCH="$(basename "$ROOT")"
[ -f "$ROOT/$SKETCH.ino" ] || { echo "the repo folder must be named TamaPoke (it is $SKETCH): clone it as TamaPoke, or see the checkout path in .github/workflows/web-installer.yml" >&2; exit 1; }

echo "== ESP32 core $CORE_VERSION"
# The index is only needed to install; a cached core skips the download.
if ! arduino-cli core list 2>/dev/null | grep -q "^esp32:esp32 *$CORE_VERSION "; then
  arduino-cli core update-index --additional-urls "$CORE_URL"
  arduino-cli core install "esp32:esp32@$CORE_VERSION" --additional-urls "$CORE_URL"
fi

echo "== libraries"
USERDIR="$(arduino-cli config get directories.user)"
mkdir -p "$USERDIR/libraries"
for spec in "${LIBS[@]}"; do
  IFS=: read -r dir repo tag <<<"$spec"
  dest="$USERDIR/libraries/$dir"
  if [ "$(git -C "$dest" describe --tags --exact-match 2>/dev/null)" != "$tag" ]; then
    rm -rf "$dest"
    git -c advice.detachedHead=false clone -q --depth 1 --branch "$tag" "https://github.com/$repo" "$dest"
  fi
  echo "$dir $tag"
done

echo "== compile"
BUILD="${BUILD_DIR:-$(mktemp -d)}"
arduino-cli compile --fqbn "$FQBN" --build-path "$BUILD" "$ROOT"

echo "== web/firmware"
FW="$ROOT/web/firmware"
cp "$BUILD/$SKETCH.ino.bootloader.bin" "$FW/bootloader.bin"
cp "$BUILD/$SKETCH.ino.partitions.bin" "$FW/partitions.bin"
cp "$BUILD/boot_app0.bin" "$FW/boot_app0.bin"
cp "$BUILD/$SKETCH.ino.bin" "$FW/app.bin"
DATA="$(arduino-cli config get directories.data)"
ESPTOOL="$(ls -d "$DATA"/packages/esp32/tools/esptool_py/*/esptool | sort -V | tail -1)"
# The all-in-one image, for tools/flash.sh users. The installer does NOT use it:
# it would overwrite the save (see tools/check_installer.py).
"$ESPTOOL" --chip esp32s3 merge-bin -o "$FW/tamapoke.bin" \
  0x0 "$FW/bootloader.bin" 0x8000 "$FW/partitions.bin" 0xe000 "$FW/boot_app0.bin" 0x10000 "$FW/app.bin"

# The installer shows this, so it has to be the version that is in app.bin.
VERSION="$(sed -n 's/^#define FW_VERSION "\(.*\)".*/\1/p' "$ROOT/$SKETCH.ino")"
[ -n "$VERSION" ] || { echo "no FW_VERSION in $SKETCH.ino" >&2; exit 1; }
sed -i.bak "s/\"version\": \"[^\"]*\"/\"version\": \"$VERSION\"/" "$ROOT/web/manifest.json"
rm -f "$ROOT/web/manifest.json.bak"
grep -q "\"version\": \"$VERSION\"" "$ROOT/web/manifest.json" || { echo "manifest version not set" >&2; exit 1; }

echo "== the installer must not touch the save"
python3 "$ROOT/tools/check_installer.py"
echo "built $VERSION"
