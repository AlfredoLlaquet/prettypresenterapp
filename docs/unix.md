# Install Pretty Music Presenter™ on OpenBSD, FreeBSD or Debian

Choose the archive for your operating system. All three downloads run on 64-bit Intel and AMD computers. The programs use your system’s Qt 6 libraries.

## Install the required packages

Open a terminal. Run the command for your system as root. On Debian, run both commands.

| System | Packages |
| --- | --- |
| OpenBSD 8.0 | `pkg_add qt6-qtbase dbus` |
| FreeBSD 15 | `pkg install qt6-base qt6-base_sqldriver-sqlite dbus` |
| Debian 13 | `apt update` followed by `apt install libqt6widgets6 libqt6network6 libqt6dbus6 libqt6sql6-sqlite qt6-qpa-plugins qt6-wayland dbus-daemon` |

OpenBSD includes the SQLite database driver in `qt6-qtbase`. On FreeBSD and Debian, the command installs it separately. The FreeBSD build uses the Quarterly package collection. Keep your Qt libraries and the SQLite driver on the same package branch.

## Install the download for your account

Return to your regular desktop account. Quit any running copy of Pretty Music Presenter. An update replaces the programs and documentation. Your listening history and settings stay in place.

In a terminal, open the folder where you saved the archive. For example, on FreeBSD, run these commands.

```sh
tar -xzf PrettyMusicPresenter-0.1.0-freebsd-15-amd64.tar.gz
cd PrettyMusicPresenter-0.1.0-freebsd-15-amd64
sh install.sh
```

On OpenBSD replace `freebsd-15` in both names with `openbsd-8.0`. On Debian replace it with `debian-13`.

The installer prints the program and documentation folders. Choose **Pretty Music Presenter** from the applications menu or run `"$HOME/.local/bin/prettymusicpresenter"` in a terminal on your desktop. Play a song in a [supported player](players.md). If your desktop has no system tray, launch the program again to reach the running copy.

### The panel on KDE Plasma

When the panel appears on Plasma 6, Pretty Music Presenter asks KWin, the KDE window manager, to run a short [script](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/plasma.h) over the desktop’s D-Bus connection. The script identifies the panel by its process number and window title. It hides the panel’s taskbar button and applies your **Always on top** choice. The app then unloads the script and removes the temporary copy. Your saved KDE window rules stay as you left them.

Where KWin scripting is unavailable, the panel uses the standard Qt window settings. A desktop may still show a taskbar button or decide which window stays on top.

### Use the optional YouTube Music extension

The installer puts the browser helper beside the main program in `$HOME/.local/bin`. Go directly to the [Firefox](players.md#firefox) or [Chromium and Chrome](players.md#chromium-and-chrome) instructions. Use the installer’s documentation folder in place of the source folder. The default location of the extension is `$HOME/.local/share/prettymusicpresenter/extension/addon`. Keep that folder in place while the browser uses the extension.

### Remove the app

Quit the program. If you registered the browser helper, [remove the browser connection](players.md#connection-problems-and-removal) first. Delete `prettymusicpresenter` and `prettymusicbridge` from `$HOME/.local/bin`. In `$HOME/.local/share`, remove the following items. If the desktop uses a different `XDG_DATA_HOME`, find these items in that folder instead.

- `applications/prettymusicpresenter.desktop`
- `icons/hicolor/512x512/apps/prettymusicpresenter.png`
- `prettymusicpresenter`, the folder containing the documentation and extension

The separate `Pretty Apps/Pretty Music Presenter` folder contains your local database. Keep that folder to preserve your history and encyclopedia.

## Build from source

Use a C++17 compiler and Qt 6.4 or newer. Install the runtime packages above and the additional tools below as root. OpenBSD needs its compiler and X Window System file sets.

| System | Additional tools |
| --- | --- |
| OpenBSD 8.0 | `pkg_add cmake-core ninja` |
| FreeBSD 15 | `pkg install cmake-core ninja pkgconf` |
| Debian 13 | `apt install build-essential cmake ninja-build pkg-config qt6-base-dev dbus-bin` |

Return to your desktop account. In a terminal, open the source folder containing `CMakeLists.txt` and run the following commands.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH='/usr/local;/usr/X11R6'
cmake --build build --parallel 2
cmake --build build --target prettymusicbridge
ctest --test-dir build --output-on-failure
./build/prettymusicpresenter
```

The third command builds the optional browser helper. You can omit that command if the desktop’s playback information is enough. The tests use a private D-Bus session for playback and an offscreen display for the interface.

## Release verification

The three release jobs use `packaging/unix-release.sh` on disposable machines. The script installs build dependencies with administrator privileges. For a personal build, use the commands in **Build from source**.

The release script runs the panel, encyclopedia and history tests. After creating the archive, it extracts the download, installs it in a temporary home folder and compares both installed programs with the build outputs. The player test sends a song and a playback command through the installed browser helper. Finally, the installed app starts with `--smoke-test` to open a temporary database and render the panel with its embedded artwork.
