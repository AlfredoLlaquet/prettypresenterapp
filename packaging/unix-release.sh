#!/bin/sh
# Use these commands only inside a disposable release machine.
set -eu

case "$*" in
    '--release openbsd') target=openbsd-8.0-amd64 ;;
    '--release freebsd') target=freebsd-15-amd64 ;;
    '--release debian') target=debian-13-amd64 ;;
    *) echo "Use --release followed by openbsd, freebsd or debian on a disposable builder." >&2; exit 2 ;;
esac
test "$(id -u)" = 0 || { echo "The release machine must be able to install packages." >&2; exit 1; }
cd "$(dirname "$0")/.."
root=$PWD
version=0.1.0
name=PrettyMusicPresenter-$version-$target
work=$(mktemp -d /tmp/music.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
build=$work/build
stage=$work/$name
export PATH="/usr/local/bin:/usr/local/sbin:/usr/X11R6/bin:$PATH"

# Keep the release packages and the compiler on the same operating system as the download.
case "$2" in
    openbsd)
        test "$(uname -srm)" = "OpenBSD 8.0 amd64"
        pkg_add -I cmake-core ninja qt6-qtbase dbus
        pkg_info | grep '^qt6-qtbase-'
        test -f /usr/local/lib/qt6/plugins/sqldrivers/libqsqlite.so
        ;;
    freebsd)
        case "$(uname -srm)" in
            "FreeBSD 15."*" amd64") ;;
            *) echo "The FreeBSD release needs an amd64 FreeBSD 15 system." >&2; exit 1 ;;
        esac

        # Use the signed Quarterly catalog even on machines that arrive configured for Latest.
        mkdir "$work/repos"
        cat > "$work/repos/FreeBSD.conf" <<'REPO'
FreeBSD-ports: {
  url: "pkg+https://pkg.freebsd.org/${ABI}/quarterly",
  enabled: true,
  signature_type: "fingerprints",
  fingerprints: "/usr/share/keys/pkg",
  mirror_type: "srv"
}
REPO
        quarterly() {
            pkg -R "$work/repos" "$@"
        }
        quarterly -vv | grep '/quarterly'
        quarterly update -f
        quarterly install -y cmake-core ninja pkgconf qt6-base qt6-base_sqldriver-sqlite dbus
        for package in qt6-base qt6-base_sqldriver-sqlite; do
            installed=$(quarterly query '%v' "$package")
            offered=$(quarterly rquery -r FreeBSD-ports '%v' "$package")
            printf '%s installed %s, Quarterly offers %s\n' "$package" "$installed" "$offered"
            test -n "$installed" && test "$installed" = "$offered" || exit 1
        done
        ;;
    debian)
        test "$(dpkg --print-architecture)" = amd64
        grep -q '^VERSION_ID="13"$' /etc/os-release
        export DEBIAN_FRONTEND=noninteractive
        apt-get -o Acquire::Retries=3 update
        apt-get -o Acquire::Retries=3 install -y --no-install-recommends \
            build-essential cmake ninja-build pkg-config qt6-base-dev \
            qt6-qpa-plugins libqt6sql6-sqlite dbus-daemon dbus-bin \
            fonts-dejavu-core ca-certificates
        dpkg-query -W qt6-base-dev libqt6sql6-sqlite
        ;;
esac

command -v dbus-run-session
if [ "$2" = openbsd ]; then
    dbus-uuidgen --ensure=/etc/machine-id
else
    dbus-uuidgen --ensure
fi
command -v c++
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
    -DCMAKE_PREFIX_PATH='/usr/local;/usr/X11R6' -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=ON \
    -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON
cmake --build "$build" --parallel 2
cmake --build "$build" --parallel 2 --target prettymusicbridge

# Exercise the packaged browser helper together with the player test below.
export QT_QPA_PLATFORM=offscreen
export XDG_RUNTIME_DIR="$work/runtime"
mkdir -m 700 "$XDG_RUNTIME_DIR"
ctest --test-dir "$build" --output-on-failure --no-tests=error -E '^players$'

mkdir -p "$stage/assets" "$stage/bin" "$stage/extension" "$root/dist"
cp "$build/prettymusicpresenter" "$build/extension/prettymusicbridge" "$stage/bin/"
cp -R extension/addon "$stage/extension/"
cp assets/presenter.png assets/bsd-first.svg "$stage/assets/"
cp -R docs "$stage/"
cp README.md LICENSE packaging/prettymusicpresenter.desktop "$stage/"
cp assets/presenter.png "$stage/prettymusicpresenter.png"

cat > "$stage/install.sh" <<'INSTALL'
#!/bin/sh
# Install the two programs, desktop entry, icon, documentation and optional browser files.
set -eu
cd "$(dirname "$0")"
: "${HOME:?Set HOME to your account’s home directory.}"
bin="$HOME/.local/bin"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
app="$data/prettymusicpresenter"
entry="$data/applications/prettymusicpresenter.desktop"
icons="$data/icons/hicolor/512x512/apps"
mkdir -p "$bin" "$app" "$data/applications" "$icons"
for program in prettymusicpresenter prettymusicbridge; do
    install -m 755 "bin/$program" "$bin/$program"
done
cp -R docs extension assets "$app/"
cp README.md LICENSE "$app/"
install -m 644 prettymusicpresenter.png "$icons/prettymusicpresenter.png"

# The desktop may use a different search path from the terminal.
awk '
/^Exec=/ {
    path = ENVIRON["HOME"] "/.local/bin/prettymusicpresenter"
    printf "Exec=\""
    for (i = 1; i <= length(path); i++) {
        c = substr(path, i, 1)
        if (c == "%") printf "%%"
        if (c == "\\" || c == "\"" || c == "$" || c == sprintf("%c", 96)) printf "\\\\"
        if (c == "\\") printf "\\"
        printf "%s", c
    }
    print "\""
    next
}
{ print }
' prettymusicpresenter.desktop > "$entry"
printf 'Installed Pretty Music Presenter in %s.\n' "$bin"
printf 'Open it from the applications menu or run %s/prettymusicpresenter.\n' "$bin"
printf 'The documentation and browser extension are in %s.\n' "$app"
INSTALL
chmod 755 "$stage/install.sh"

archive="$root/dist/$name.tar.gz"
(cd "$work" && tar -czf "$archive" "$name")
mkdir -p "$work/check" "$work/Test Listener"
export HOME="$work/Test Listener"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share"
cd "$work/check"
tar -xzf "$archive"
sh "$name/install.sh"
installed="$HOME/.local/bin"
cmp "$build/prettymusicpresenter" "$installed/prettymusicpresenter"
cmp "$build/extension/prettymusicbridge" "$installed/prettymusicbridge"
test -f "$XDG_DATA_HOME/prettymusicpresenter/extension/addon/manifest.json"
test -s "$XDG_DATA_HOME/icons/hicolor/512x512/apps/prettymusicpresenter.png"
grep -Fx "Exec=\"$installed/prettymusicpresenter\"" "$XDG_DATA_HOME/applications/prettymusicpresenter.desktop"
dbus-run-session -- "$build/players_test" --bridge "$installed/prettymusicbridge"
dbus-run-session -- "$installed/prettymusicpresenter" --smoke-test
printf 'Verified %s\n' "$archive"
