#!/bin/bash
# Run on a Mac with Apple's command line tools and the macOS Qt binaries on PATH.
set -euo pipefail

[[ $(uname -s) == Darwin ]] || { echo "Build the Mac release on macOS." >&2; exit 1; }
architecture=$(uname -m)
case "$architecture" in
    x86_64|arm64) ;;
    *) echo "Unsupported Mac processor $architecture." >&2; exit 1 ;;
esac
source_dir=$(cd "$(dirname "$0")/.." && pwd)
qt_bin=$(dirname "$(command -v macdeployqt)")
qt_prefix=$("$qt_bin/qmake" -query QT_INSTALL_PREFIX)
qt_version=$("$qt_bin/qmake" -query QT_VERSION)
qt_plugins=$("$qt_bin/qmake" -query QT_INSTALL_PLUGINS)
version=0.1.0
name="Pretty Music Presenter"
image="PrettyMusicPresenter-$version-macos-$architecture.dmg"
work=$(mktemp -d "${TMPDIR:-/tmp}/pretty-music.XXXXXXXX")
build="$work/build"
payload="$work/image"
app="$payload/$name.app"
contents="$app/Contents"
main="$contents/MacOS/$name"
helper="$contents/MacOS/prettymusicbridge"
mount="$work/mounted"
icon="$source_dir/assets/presenter.icns"
generated_icon=no
mounted=no

eject_image() {
    # Spotlight and code signature checks can briefly hold the mounted image open.
    for delay in 0 2 4 8 12; do
        sleep "$delay"
        if diskutil eject "$mount"; then
            mounted=no
            return 0
        fi
    done
    echo "The image is still mounted at $mount." >&2
    return 1
}

cleanup() {
    if [[ $mounted == yes ]]; then
        eject_image || return
    fi
    if [[ $generated_icon == yes ]]; then rm -f "$icon"; fi
    rm -rf "$work"
}
trap cleanup EXIT

if [[ ! -e $icon ]]; then
    set_dir="$work/presenter.iconset"
    mkdir "$set_dir"
    for size in 16 32 128 256 512; do
        sips -z "$size" "$size" "$source_dir/assets/presenter.png" --out "$set_dir/icon_${size}x${size}.png" >/dev/null
        pixels=$((size * 2))
        sips -z "$pixels" "$pixels" "$source_dir/assets/presenter.png" --out "$set_dir/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$set_dir" -o "$work/presenter.icns"
    cp "$work/presenter.icns" "$icon"
    generated_icon=yes
fi

cmake -S "$source_dir" -B "$build" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH="$qt_prefix" \
    -DCMAKE_OSX_ARCHITECTURES="$architecture" -DCMAKE_OSX_DEPLOYMENT_TARGET=14.4
cmake --build "$build" --parallel 3
cmake --build "$build" --target prettymusicbridge --parallel 3
ctest --test-dir "$build" --output-on-failure --no-tests=error

mkdir -p "$payload/extension" "$payload/assets" "$mount"
cp "$source_dir/assets/presenter.png" "$source_dir/assets/bsd-first.svg" "$payload/assets/"
ditto "$build/$name.app" "$app"
cp "$build/extension/prettymusicbridge" "$helper"
ditto "$source_dir/extension/addon" "$payload/extension/addon"
ditto "$source_dir/docs" "$payload/docs"
cp "$source_dir/LICENSE" "$source_dir/README.md" "$payload/"
if [[ -d "$qt_prefix/LICENSES" ]]; then ditto "$qt_prefix/LICENSES" "$payload/Qt licenses"; fi
printf 'This image contains Qt %s. The matching Qt source code is available at\nhttps://download.qt.io/archive/qt/%s/%s/single/\n' \
    "$qt_version" "${qt_version%.*}" "$qt_version" > "$payload/Component sources.txt"
ln -s /Applications "$payload/Applications"

plist="$contents/Info.plist"
plutil -lint "$plist"
if plutil -extract LSMinimumSystemVersion raw "$plist" >/dev/null 2>&1; then
    plutil -replace LSMinimumSystemVersion -string 14.4 "$plist"
else
    plutil -insert LSMinimumSystemVersion -string 14.4 "$plist"
fi
[[ -n $(plutil -extract NSAppleEventsUsageDescription raw "$plist") ]]
[[ $(plutil -extract CFBundleShortVersionString raw "$plist") == "$version" ]]
[[ -s "$contents/Resources/presenter.icns" ]]

"$qt_bin/macdeployqt" "$app" -executable="$helper" -no-strip
plugins="$contents/PlugIns"
for plugin in platforms/libqcocoa.dylib platforms/libqoffscreen.dylib sqldrivers/libqsqlite.dylib \
              imageformats/libqjpeg.dylib tls/libqsecuretransportbackend.dylib; do
    if [[ ! -s "$plugins/$plugin" ]]; then
        mkdir -p "$plugins/$(dirname "$plugin")"
        cp "$qt_plugins/$plugin" "$plugins/$plugin"
    fi
done
find "$plugins/sqldrivers" -type f ! -name libqsqlite.dylib -delete
for framework in Core Gui Widgets Network Sql; do
    [[ -s "$contents/Frameworks/Qt$framework.framework/Qt$framework" ]] || {
        echo "The app is missing the Qt $framework framework." >&2
        exit 1
    }
done

# Both executables must locate Qt inside the app, even after the app moves.
for program in "$main" "$helper"; do
    lipo "$program" -verify_arch "$architecture"
    local_path='@executable_path/../Frameworks'
    has_local_path=no
    while IFS= read -r path; do
        case "$path" in
            "$local_path"|'@loader_path/../Frameworks') has_local_path=yes ;;
            "$qt_prefix"/*|"$build"/*) install_name_tool -delete_rpath "$path" "$program" ;;
        esac
    done < <(otool -l "$program" | awk '/cmd LC_RPATH/{getline; getline; sub(/^[[:space:]]*path /,""); sub(/ \(offset [0-9]+\)$/,""); print}')
    if [[ $has_local_path == no ]]; then
        install_name_tool -add_rpath "$local_path" "$program"
    fi
    if otool -L "$program" | grep -F "$qt_prefix/" >/dev/null; then
        echo "The executable at $program still depends on the build machine’s Qt installation." >&2
        exit 1
    fi
done

# Sign the nested code before sealing its enclosing app.
while IFS= read -r -d '' library; do
    codesign --force --timestamp=none --sign - "$library"
done < <(find "$plugins" "$contents/Frameworks" -type f -name '*.dylib' -print0)
for framework in "$contents"/Frameworks/*.framework; do
    codesign --force --timestamp=none --sign - "$framework"
done
codesign --force --timestamp=none --sign - "$helper"
codesign --force --timestamp=none --sign - "$app"
codesign --verify --deep --strict --verbose=2 "$app"

hdiutil create -quiet -volname "$name" -srcfolder "$payload" -format UDZO -fs HFS+ "$work/$image"
hdiutil verify "$work/$image"
hdiutil attach -nobrowse -readonly -mountpoint "$mount" "$work/$image"
mounted=yes
installed="$mount/$name.app"
codesign --verify --deep --strict "$installed"
[[ -s "$mount/extension/addon/manifest.json" && -s "$mount/docs/players.md" ]]
unset DYLD_FRAMEWORK_PATH DYLD_LIBRARY_PATH DYLD_FALLBACK_FRAMEWORK_PATH DYLD_FALLBACK_LIBRARY_PATH
unset QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH QT_QPA_PLATFORM
"$installed/Contents/MacOS/$name" --smoke-test
"$build/players_test" --bridge "$installed/Contents/MacOS/prettymusicbridge"
eject_image
mkdir -p "$source_dir/dist"
mv "$work/$image" "$source_dir/dist/$image"
shasum -a 256 "$source_dir/dist/$image"
