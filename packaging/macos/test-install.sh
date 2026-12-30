#!/bin/bash
# Copy the finished app as Finder does, then launch it after ejecting the disk image.
set -euo pipefail
source_dir=$(cd "$(dirname "$0")/../.." && pwd)
image=$1
work=$(mktemp -d "${TMPDIR:-/tmp}/presenter-check.XXXXXXXX")
mount="$work/mounted"
app="$work/Applications/Pretty Presenter.app"
contents="$app/Contents"
installed="$contents/MacOS/Pretty Presenter"
helper="$contents/MacOS/prettypresenterbridge"
mounted=no
eject_image() {
    # Give Spotlight and code signature checks time to release the volume.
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
    if [[ $mounted == yes ]]; then eject_image || return; fi
    rm -rf "$work"
}
trap cleanup EXIT
mkdir "$mount" "$work/Applications"
hdiutil verify "$image"
hdiutil attach -nobrowse -readonly -mountpoint "$mount" "$image"
mounted=yes
[[ $(readlink "$mount/Applications") == /Applications ]]
cmp "$mount/extension/addon/manifest.json" "$source_dir/extension/addon/manifest.json"
ditto "$mount/Pretty Presenter.app" "$app"
eject_image
codesign --verify --deep --strict --verbose=2 "$app"
for program in "$installed" "$helper"; do
    architectures=$(lipo -archs "$program")
    echo "$program contains $architectures."
    for required in x86_64 arm64; do
        case " $architectures " in
            *" $required "*) ;;
            *) echo "Missing $required in $program." >&2; exit 1 ;;
        esac
    done
done
for file in README.md LICENSE assets/presenter.png docs/banner.png docs/detailed-banner.png docs/details.png docs/square.png extension/addon/manifest.json; do
    cmp "$source_dir/$file" "$contents/Resources/$file"
done
unset DYLD_FRAMEWORK_PATH DYLD_LIBRARY_PATH DYLD_FALLBACK_FRAMEWORK_PATH DYLD_FALLBACK_LIBRARY_PATH
unset QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH QT_QPA_PLATFORM QTDIR
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
cd "$work"
"$installed" --smoke-test
"$helper" </dev/null
if [[ -n ${2:-} ]]; then "$2" --bridge "$helper"; fi
rm -rf "$app"
[[ ! -e "$app" ]]
echo "Installed, opened and removed the universal app on $(uname -m)."
