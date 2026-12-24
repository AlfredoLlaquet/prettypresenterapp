#!/usr/bin/env bash
# Run only in a clean release account on a fresh X11 display and D-Bus session.
set -euo pipefail
id=org.thecrumbs.PrettyPresenter
if flatpak --user info "$id" >/dev/null 2>&1 || [ -e "$HOME/.var/app/$id" ] || [ -e "$HOME/.local/share/prettypresenter" ]; then
    echo "Use a fresh account to test the installer." >&2
    exit 1
fi
flatpak --user install --noninteractive --bundle "${1:?Pass the Linux bundle}"
trap 'flatpak kill "$id" >/dev/null 2>&1 || true' EXIT
prefix=$(flatpak --user info --show-location "$id")/files
flatpak --user info "$id"
test -s "$prefix/share/metainfo/$id.metainfo.xml"
test -s "$prefix/share/icons/hicolor/512x512/apps/$id.png"
grep -Fx "Icon=$id" "$prefix/share/applications/$id.desktop"
cmp README.md "$prefix/share/doc/prettypresenter/README.md"
cmp docs/banner.png "$prefix/share/doc/prettypresenter/docs/banner.png"
timeout 40 flatpak run --env=QT_QPA_PLATFORM=xcb "$id" --smoke-test
setup="$prefix/share/prettypresenter/browser.py"
python3 "$setup" addon
cmp extension/addon/manifest.json "$HOME/.local/share/prettypresenter/extension/addon/manifest.json"
python3 "$setup" firefox
python3 "$setup" chromium abcdefghijklmnopabcdefghijklmnop
python3 "$setup" chrome abcdefghijklmnopabcdefghijklmnop
timeout 100 /usr/bin/python3 -u packaging/flatpak/test-session.py
python3 "$setup" remove
test ! -e "$HOME/.mozilla/native-messaging-hosts/org.prettyapps.presenter.json"
test ! -e "$HOME/.local/share/prettypresenter/prettypresenterbridge"
flatpak --user uninstall --noninteractive "$id"
test -s "$HOME/.var/app/$id/data/Pretty Apps/Pretty Presenter/music.sqlite"
