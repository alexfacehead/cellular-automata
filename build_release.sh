#!/bin/bash
# Builds CellularAutomata.app (double-clickable, with SFML bundled inside) and
# CellularAutomata.dmg for sharing. macOS only; needs `brew install sfml@2`.
set -euo pipefail
cd "$(dirname "$0")"

APP_NAME="CellularAutomata"
BUNDLE="${APP_NAME}.app"
BINARY="cellular_automata"
VERSION="2.0.0"
SFML="$(brew --prefix sfml@2)"
FREETYPE_LIB="$(brew --prefix freetype)/lib"
LIBPNG_LIB="$(brew --prefix libpng)/lib"
BUILD_DIR="$(mktemp -d)"
trap 'rm -rf "${BUILD_DIR}"' EXIT

echo "==> Building ${BUNDLE}..."

# ── 1. Compile, looking for libraries inside the bundle ────────────
g++ -std=c++17 -O2 src/*.cpp \
    -I"${SFML}/include" -L"${SFML}/lib" \
    -lsfml-graphics -lsfml-window -lsfml-system -lobjc \
    -Wl,-rpath,@executable_path/../Frameworks \
    -o "${BUILD_DIR}/${BINARY}"

# ── 2. Bundle layout ───────────────────────────────────────────────
rm -rf "${BUNDLE}"
mkdir -p "${BUNDLE}/Contents/MacOS" "${BUNDLE}/Contents/Frameworks" "${BUNDLE}/Contents/Resources/resources"
cp "${BUILD_DIR}/${BINARY}" "${BUNDLE}/Contents/MacOS/"
cp resources/arial.ttf "${BUNDLE}/Contents/Resources/resources/"

# ── 3. Icon ────────────────────────────────────────────────────────
ICONSET="${BUILD_DIR}/AppIcon.iconset"
mkdir -p "${ICONSET}"
for size in 16 32 128 256 512; do
    sips -z ${size} ${size} resources/icon.png --out "${ICONSET}/icon_${size}x${size}.png" >/dev/null
    sips -z $((size * 2)) $((size * 2)) resources/icon.png --out "${ICONSET}/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "${ICONSET}" -o "${BUNDLE}/Contents/Resources/AppIcon.icns"

# ── 4. Copy SFML and what it depends on, and point everything at @rpath ──
FW="${BUNDLE}/Contents/Frameworks"
cp "${SFML}/lib/libsfml-graphics.2.6.dylib" "${SFML}/lib/libsfml-window.2.6.dylib" \
   "${SFML}/lib/libsfml-system.2.6.dylib" "${FREETYPE_LIB}/libfreetype.6.dylib" \
   "${LIBPNG_LIB}/libpng16.16.dylib" "${FW}/"
chmod u+w "${FW}"/*.dylib

for lib in "${FW}"/*.dylib; do
    install_name_tool -id "@rpath/$(basename "$lib")" "$lib" 2>/dev/null
    install_name_tool -add_rpath "@loader_path" "$lib" 2>/dev/null || true
done

# Rewrite every reference to a Homebrew path, in the binary and in each library.
for target in "${BUNDLE}/Contents/MacOS/${BINARY}" "${FW}"/*.dylib; do
    otool -L "$target" | awk 'NR > 1 { print $1 }' | while read -r dep; do
        name="$(basename "$dep")"
        if [ -f "${FW}/${name}" ] && [ "$dep" != "@rpath/${name}" ]; then
            install_name_tool -change "$dep" "@rpath/${name}" "$target" 2>/dev/null
        fi
    done
done

# ── 5. Info.plist ──────────────────────────────────────────────────
cat > "${BUNDLE}/Contents/Info.plist" << PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN"
  "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>Cellular Automata</string>
    <key>CFBundleDisplayName</key>
    <string>Cellular Automata</string>
    <key>CFBundleIdentifier</key>
    <string>com.alexhugli.cellular-automata</string>
    <key>CFBundleVersion</key>
    <string>${VERSION}</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleExecutable</key>
    <string>${BINARY}</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>LSMinimumSystemVersion</key>
    <string>12.0</string>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.education</string>
    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
PLIST

# ── 6. Sign (ad hoc) so macOS will run the modified libraries ──────
codesign --force --deep --sign - "${BUNDLE}" 2>/dev/null

# ── 7. Disk image ──────────────────────────────────────────────────
DMG="${APP_NAME}.dmg"
rm -f "${DMG}"
hdiutil create -volname "${APP_NAME}" -srcfolder "${BUNDLE}" -ov -format UDZO "${DMG}" -quiet

echo "==> Done."
echo "    Open it:   open ${BUNDLE}"
echo "    Share it:  ${DMG}"
