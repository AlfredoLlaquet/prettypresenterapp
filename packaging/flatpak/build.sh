#!/usr/bin/env bash
# Build the commit in a temporary directory, using the installed KDE 6.11 SDK.
set -euo pipefail
root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
mkdir -p "${1:?Pass an output directory}"
out=$(realpath "$1")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
id=org.thecrumbs.PrettyPresenter
mkdir source
git -C "$root" archive HEAD | tar -xf - -C source
recipe=source/packaging/flatpak
version=$(awk '/^project\(PrettyPresenter VERSION / {print $3}' source/CMakeLists.txt)
test -n "$version"
cp "$recipe/$id.json" .
sed -e "s/@VERSION@/$version/g" -e "s/@DATE@/$(git -C "$root" log -1 --format=%cs)/g" \
    "$recipe/$id.metainfo.xml.in" > "$recipe/$id.metainfo.xml"
flatpak-builder --arch=x86_64 --disable-rofiles-fuse --repo=repo build "$id.json"
flatpak build-bundle --arch=x86_64 --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo \
    repo "$out/PrettyPresenter-$version-Linux-x86_64.flatpak" "$id" stable
