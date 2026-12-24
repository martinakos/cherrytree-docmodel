#!/bin/bash
# Make "CherryTree DocModel.app", with all the libraries it needs inside, and a .dmg with it.
# Usage: scripts/macos_make_dmg.sh BUILD_DIR
# BUILD_DIR has the finished build. The libraries come from Homebrew, with dylibbundler.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$(cd "$1" && pwd)"
BREW="$(brew --prefix)"
NAME="CherryTree DocModel"
VERSION="$(sed -n 's/^#define PACKAGE_VERSION "\(.*\)"$/\1/p' "${ROOT}/config.h")"
VERSION_NUMBERS="$(sed -n 's/^#define PACKAGE_VERSION_WINDOWS_STR "\(.*\)"$/\1/p' "${ROOT}/config.h")"
ARCH="$(uname -m)"
OUT="${BUILD}/macos"
APP="${OUT}/dmg/${NAME}.app"
RES="${APP}/Contents/Resources"
EXE="${APP}/Contents/MacOS/cherrytree-docmodel"
DMG="${BUILD}/CherryTree-DocModel-${VERSION}-macos-${ARCH}.dmg"

rm -rf "${OUT}" "${DMG}"
mkdir -p "${APP}/Contents/MacOS" "${RES}/lib"

echo "program and its data..."
cmake --install "${BUILD}" --prefix "${OUT}/install" > /dev/null
cp "${BUILD}/cherrytree-docmodel" "${EXE}"
strip -x "${EXE}"
cp -R "${OUT}/install/share" "${RES}/share"
cp "${ROOT}/license.txt" "${RES}/"

echo "data of the libraries..."
mkdir -p "${RES}/share/glib-2.0/schemas" "${RES}/share/icons"
cp -L "${BREW}"/share/glib-2.0/schemas/*.xml "${RES}/share/glib-2.0/schemas/"
glib-compile-schemas "${RES}/share/glib-2.0/schemas"
cp -RL "${BREW}/share/gtksourceview-4" "${RES}/share/"
cp -RL "${BREW}/share/icons/Adwaita" "${BREW}/share/icons/hicolor" "${RES}/share/icons/"
rm -rf "${RES}/share/icons/Adwaita/cursors"

echo "modules that the libraries load..."
PIXBUF="lib/gdk-pixbuf-2.0/2.10.0"
mkdir -p "${RES}/${PIXBUF}/loaders" "${RES}/lib/gtk-3.0/3.0.0/printbackends" "${RES}/lib/enchant-2"
cp -L "${BREW}/${PIXBUF}"/loaders/*.so "${RES}/${PIXBUF}/loaders/"
gdk-pixbuf-query-loaders "${BREW}/${PIXBUF}"/loaders/*.so \
  | sed "s|\"[^\"]*/loaders/|\"@executable_path/../Resources/${PIXBUF}/loaders/|" > "${RES}/${PIXBUF}/loaders.cache"
cp -L "${BREW}"/lib/gtk-3.0/3.0.0/printbackends/*.so "${RES}/lib/gtk-3.0/3.0.0/printbackends/"
# spelling: with the dictionaries of macOS
cp -L "${BREW}"/lib/enchant-2/enchant_applespell.so "${RES}/lib/enchant-2/"
cp -RL "${BREW}/share/enchant-2" "${RES}/share/"
chmod -R u+w "${APP}"

echo "libraries..."
BUNDLER_ARGS=(-x "${EXE}")
while IFS= read -r -d '' module; do
  BUNDLER_ARGS+=(-x "${module}")
done < <(find "${RES}/lib" -name '*.so' -print0)
dylibbundler -of -cd -b "${BUNDLER_ARGS[@]}" -d "${RES}/lib/" -p "@executable_path/../Resources/lib/" \
  -s "${BREW}/lib" < /dev/null > "${OUT}/dylibbundler.log" 2>&1 || { tail -30 "${OUT}/dylibbundler.log"; exit 1; }
# every library is now named with its place in the app. The folders to search are not needed, and
# macOS refuses a library that has the same one twice
while IFS= read -r -d '' binary; do
  while folder="$(otool -l "${binary}" | awk '$2 == "LC_RPATH" {found = 1} found && $1 == "path" {print $2; exit}')"
        [ -n "${folder}" ]; do
    install_name_tool -delete_rpath "${folder}" "${binary}" 2> /dev/null
  done
done < <(find "${APP}/Contents" -type f \( -name '*.dylib' -o -name '*.so' -o -name cherrytree-docmodel \) -print0)
# a module that is built as a library has its own name too
install_name_tool -id "@executable_path/../Resources/${PIXBUF}/loaders/libpixbufloader_svg.so" \
  "${RES}/${PIXBUF}/loaders/libpixbufloader_svg.so" 2> /dev/null

echo "icon..."
ICONSET="${OUT}/cherrytree.iconset"
mkdir -p "${ICONSET}"
for size in 16 32 128 256 512; do
  rsvg-convert -w ${size} -h ${size} "${ROOT}/icons/cherrytree-docmodel.svg" -o "${ICONSET}/icon_${size}x${size}.png"
  rsvg-convert -w $((size * 2)) -h $((size * 2)) "${ROOT}/icons/cherrytree-docmodel.svg" -o "${ICONSET}/icon_${size}x${size}@2x.png"
done
iconutil -c icns -o "${RES}/cherrytree.icns" "${ICONSET}"

echo "description of the app..."
MIN_MACOS="$(find "${APP}/Contents" \( -name '*.dylib' -o -name '*.so' -o -name cherrytree-docmodel -type f \) -exec vtool -show-build {} \; \
  | awk '$1 == "minos" {print $2}' | sort -t. -k1,1n -k2,2n | tail -1)"
document_type() { # NAME EXTENSION RANK
  cat << PLIST
    <dict>
      <key>CFBundleTypeName</key><string>$1</string>
      <key>CFBundleTypeRole</key><string>Editor</string>
      <key>CFBundleTypeExtensions</key><array><string>$2</string></array>
      <key>CFBundleTypeIconFile</key><string>cherrytree</string>
      <key>LSHandlerRank</key><string>$3</string>
    </dict>
PLIST
}
cat > "${APP}/Contents/Info.plist" << PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>${NAME}</string>
  <key>CFBundleDisplayName</key><string>${NAME}</string>
  <key>CFBundleIdentifier</key><string>net.giuspen.cherrytree-docmodel</string>
  <key>CFBundleExecutable</key><string>cherrytree-docmodel</string>
  <key>CFBundleIconFile</key><string>cherrytree</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleShortVersionString</key><string>${VERSION}</string>
  <key>CFBundleVersion</key><string>${VERSION_NUMBERS}</string>
  <key>LSMinimumSystemVersion</key><string>${MIN_MACOS}</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>CFBundleDocumentTypes</key>
  <array>
$(document_type "CherryTree DocModel SQLite Document" ctbx Owner)
$(document_type "CherryTree DocModel SQLite Zipped" ctxx Owner)
$(document_type "CherryTree DocModel XML Document" ctdx Owner)
$(document_type "CherryTree DocModel XML Zipped" ctzx Owner)
$(document_type "CherryTree SQLite Document" ctb Alternate)
$(document_type "CherryTree SQLite Zipped" ctx Alternate)
$(document_type "CherryTree XML Document" ctd Alternate)
$(document_type "CherryTree XML Zipped" ctz Alternate)
  </array>
</dict>
</plist>
PLIST
plutil -lint "${APP}/Contents/Info.plist"

echo "signature..."
# without a certificate; the processors of Apple refuse a program without any signature
find "${RES}/lib" -type f \( -name '*.dylib' -o -name '*.so' \) -exec codesign --force --sign - {} \; 2> /dev/null
codesign --force --sign - "${APP}"
codesign --verify --deep --strict "${APP}"

echo "dmg..."
ln -s /Applications "${OUT}/dmg/Applications"
hdiutil create -volname "${NAME}" -srcfolder "${OUT}/dmg" -format UDZO -ov "${DMG}" > /dev/null
echo "macOS ${MIN_MACOS} or later, ${ARCH}: $(du -h "${DMG}" | cut -f1) ${DMG}"
