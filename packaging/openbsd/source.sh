#!/bin/sh
# Run from the repository root on the Linux release host with GNU tar and xz.
# The port and the public download use one copy of each tracked source file.
set -eu
out=${1:?Supply the folder for the source archive and its OpenBSD checksum.}
version=$(awk '$1 == "V" && $2 == "=" {print $3}' packaging/openbsd/port/Makefile)
test -n "$version"
grep -Fq "project(PrettyPresenter VERSION $version LANGUAGES CXX)" CMakeLists.txt
name="prettypresenter-$version"
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# The maintenance record can change while a release is being verified.
git ls-files -z -- . ':!BETTER_AGENTS.md' > "$work/files"
test -s "$work/files"
tar --format=ustar --owner=0 --group=0 --numeric-owner --mtime=@0 \
    --mode='u+rwX,go+rX,go-w' --transform="s,^,$name/," \
    --create --file="$work/archive.tar" --null --no-recursion --files-from="$work/files"
file="$name.tar.xz"
xz -6 --threads=1 -c "$work/archive.tar" > "$out/$file"
openssl dgst -sha256 -binary "$out/$file" > "$work/digest"
digest=$(openssl base64 -A -in "$work/digest")
{
    printf 'SHA256 (%s) = %s\n' "$file" "$digest"
    printf 'SIZE (%s) = %s\n' "$file" "$(stat -c %s "$out/$file")"
} > "$out/distinfo"
cat "$out/distinfo"
