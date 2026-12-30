#!/bin/sh
# Use only on disposable amd64 release machines. The installation checks remove
# the newly installed package after testing the desktop app and browser helper.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
version=0.4.0
export PATH="/usr/local/bin:/usr/local/sbin:/usr/X11R6/bin:$PATH"

case "$*" in
    '--build openbsd'|'--install openbsd')
        test "$(uname -srm)" = "OpenBSD 8.0 amd64"
        package="prettypresenter-$version.tgz"
        ;;
    '--build freebsd quarterly'|'--install freebsd quarterly'|'--install freebsd latest')
        test "$(uname -sm)" = "FreeBSD amd64"
        major=$(freebsd-version -u | cut -d . -f1)
        case "$major" in 14|15) ;; *) exit 2 ;; esac
        package="prettypresenter-$version-FreeBSD-$major-amd64.pkg"
        ;;
    *) echo "Choose --build or --install and specify openbsd or freebsd quarterly." >&2; exit 2 ;;
esac
test "$(id -u)" = 0
test ! -e /usr/local/bin/prettypresenter
test ! -e /usr/local/bin/prettypresenterbridge
work=$(mktemp -d /tmp/presenter.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
mkdir -p "$root/dist"
package="$root/dist/$package"

# Retry mirror failures. Never suppress a failed build, checksum or test.
retry_download() {
    for delay in 5 15 30; do
        if "$@"; then return 0; fi
        printf 'The download failed. Retrying in %s seconds.\n' "$delay" >&2
        sleep "$delay"
    done
    "$@"
}

freebsd_pkg() {
    pkg -R "$work/repos" "$@"
}

if [ "$2" = freebsd ]; then
    # Keep the choice local to this job even when the image defaults to Latest.
    mkdir "$work/repos"
    cat > "$work/repos/FreeBSD.conf" <<REPO
FreeBSD-ports: {
  url: "pkg+https://pkg.freebsd.org/\${ABI}/$3",
  enabled: true,
  signature_type: "fingerprints",
  fingerprints: "/usr/share/keys/pkg",
  mirror_type: "srv"
}
REPO
    freebsd_pkg -vv | grep "/$3"
    retry_download freebsd_pkg update -f
fi

if [ "$1" = --build ]; then
    case "$2" in
        freebsd)
            retry_download freebsd_pkg install -y cmake-core ninja pkgconf python3 \
                qt6-base qt6-wayland qt6-base_sqldriver-sqlite dbus
            for dependency in qt6-base qt6-wayland qt6-base_sqldriver-sqlite; do
                installed=$(freebsd_pkg query '%v' "$dependency")
                offered=$(freebsd_pkg rquery -r FreeBSD-ports '%v' "$dependency")
                printf '%s installed %s, Quarterly offers %s\n' "$dependency" "$installed" "$offered"
                test -n "$installed" && test "$installed" = "$offered" || exit 1
            done
            build="$work/build"
            cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
                -DCMAKE_PREFIX_PATH='/usr/local;/usr/X11R6' -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=ON \
                -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON -DCMAKE_INSTALL_PREFIX=/usr/local
            cmake --build "$build" --parallel 2
            DESTDIR="$work/stage" cmake --install "$build" --strip
            python3 packaging/freebsd/package.py "$work" "$root/dist"
            dbus-uuidgen --ensure
            ;;
        openbsd)
            mirror=https://cdn.openbsd.org/pub/OpenBSD/8.0
            retry_download env PKG_PATH="$mirror/packages/amd64/" pkg_add -I \
                cmake-core ninja qt6-qtbase dbus desktop-file-utils gtk4-update-icon-cache xz
            (
                cd "$work"
                retry_download ftp -o SHA256.sig "$mirror/SHA256.sig"
                retry_download ftp -o ports.tar.gz "$mirror/ports.tar.gz"
                signify -C -p /etc/signify/openbsd-80-base.pub -x SHA256.sig ports.tar.gz
                tar -xzf ports.tar.gz -C /usr
            )
            port=/usr/ports/mystuff/audio/prettypresenter
            mkdir -p "$port" /usr/ports/distfiles
            cp -R packaging/openbsd/port/. "$port/"
            cp port-source/distinfo "$port/"
            cp "port-source/prettypresenter-$version.tar.xz" /usr/ports/distfiles/
            (cd "$port" && make MAKE_JOBS=2 package)
            cp "$(cd "$port" && make show=PKGFILE)" "$package"
            build=$(cd "$port" && make show=WRKBUILD)
            dbus-uuidgen --ensure=/etc/machine-id
            ;;
    esac
    test -s "$package"
    export XDG_RUNTIME_DIR="$work/runtime"
    mkdir -m 700 "$XDG_RUNTIME_DIR"
    ctest --test-dir "$build" --output-on-failure --no-tests=error -E '^players$'
    # The player test runs with the installed helper on the clean machine.
    mkdir -p checks
    cp "$build/players_test" checks/
    exit 0
fi

# This machine receives the package and the player test, but no build tree.
test -s "$package"
case "$2" in
    openbsd)
        (cd dist && retry_download env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add "$package")
        pkg_info -e "prettypresenter-$version"
        dbus-uuidgen --ensure=/etc/machine-id
        ;;
    freebsd)
        retry_download freebsd_pkg install -y "$package"
        test "$(freebsd_pkg query '%v' prettypresenter)" = "$version"
        freebsd_pkg check -s prettypresenter
        for dependency in qt6-base qt6-wayland qt6-base_sqldriver-sqlite; do
            freebsd_pkg query '%n %v' "$dependency"
            test "$(freebsd_pkg query '%v' "$dependency")" = "$(freebsd_pkg rquery -r FreeBSD-ports '%v' "$dependency")"
        done
        dbus-uuidgen --ensure
        ;;
esac
export QT_QPA_PLATFORM=offscreen
export HOME="$work/Test Listener" XDG_RUNTIME_DIR="$work/runtime"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share"
mkdir -m 700 "$HOME" "$XDG_RUNTIME_DIR"
cd "$HOME"
share=/usr/local/share
guide="$share/doc/prettypresenter"
cmp "$guide/README.md" "$root/README.md"
for file in assets/bsd-first.svg assets/presenter.png docs/banner.png docs/detailed-banner.png docs/details.png docs/square.png LICENSE; do
    cmp "$guide/$file" "$root/$file"
done
for file in manifest.json song.js connection.js; do
    cmp "$share/prettypresenter/extension/addon/$file" "$root/extension/addon/$file"
done
grep -Fx 'Name=Pretty Presenter™' "$share/applications/prettypresenter.desktop"
grep -Fx 'Exec=prettypresenter' "$share/applications/prettypresenter.desktop"
cmp "$share/icons/hicolor/512x512/apps/prettypresenter.png" "$root/assets/presenter.png"
dbus-run-session -- /usr/local/bin/prettypresenter --smoke-test
/usr/local/bin/prettypresenterbridge --register firefox
hosts="$HOME/.mozilla/native-messaging-hosts"
current="$hosts/prettypresenterbridge.json"
previous="$hosts/org.prettyapps.presenter.json"
grep -F '"name": "prettypresenterbridge"' "$current"
sed 's/"name": "prettypresenterbridge"/"name": "org.prettyapps.presenter"/' "$current" > "$previous"
rm "$current"
/usr/local/bin/prettypresenterbridge --register firefox
test ! -e "$previous"
grep -F '/usr/local/bin/prettypresenterbridge' "$current"
echo '{"name":"org.prettyapps.presenter","path":"/elsewhere"}' > "$previous"
/usr/local/bin/prettypresenterbridge --register firefox
grep -F '/elsewhere' "$previous"
install -m 755 "$root/checks/players_test" "$work/players_test"
dbus-run-session -- "$work/players_test" --bridge /usr/local/bin/prettypresenterbridge
case "$2" in
    openbsd) pkg_delete prettypresenter ;;
    freebsd) freebsd_pkg delete -y prettypresenter ;;
esac
test ! -e /usr/local/bin/prettypresenter
test ! -e /usr/local/bin/prettypresenterbridge
test ! -e "$share/applications/prettypresenter.desktop"
test ! -e "$guide/README.md"
printf 'Installed, tested and removed %s.\n' "$package"
