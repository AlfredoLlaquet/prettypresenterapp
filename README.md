# <a href="assets/presenter.png"><img align="right" src="assets/presenter.png" width="150" height="150" alt="The red-haired DJ in headphones"></a> Pretty Music Presenter™

Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**.

You know that song. You heard it last summer. Or was it the summer before? Pretty Music Presenter™ can tell you when you played it, who recorded it and what else you listened to that day.

Keep playing music in your usual application. A small panel on your desktop follows the song. You can make the panel as discreet as a single line above the taskbar or give it room for a record cover and a short history of the band. Your listening history and music encyclopedia live on your computer.

[![The wide banner with the DJ, song title, artist, album and playback controls](docs/banner.png)](docs/banner.png)

The illustrations use a fictional recording. When a player supplies a cover, it takes the DJ’s place.

<table><tr><td width="112"><a href="https://github.com/AlfredoLlaquet/bsd-first"><img src="assets/bsd-first.svg" width="88" alt="BSD first"></a></td><td>We build and test on BSD from the beginning. The same application runs on OpenBSD, FreeBSD, Linux, macOS and Windows.</td></tr></table>

## Contents

- [Install version 0.1.0](#install-version-010)
  - [OpenBSD, FreeBSD and Linux](#openbsd-freebsd-and-linux)
  - [Mac](#mac)
  - [Windows](#windows)
- [Play your first song](#play-your-first-song)
  - [Choose the player](#choose-the-player)
  - [Use the panel and the tray icon](#use-the-panel-and-the-tray-icon)
- [Arrange the panel](#arrange-the-panel)
  - [Save your own layout](#save-your-own-layout)
- [Find a song you heard before](#find-a-song-you-heard-before)
- [Build your music encyclopedia](#build-your-music-encyclopedia)
- [Look after your data](#look-after-your-data)
- [About the Author](#about-the-author)
- [Nerd Section](#nerd-section)
  - [Build from source](#build-from-source)
  - [How the parts work together](#how-the-parts-work-together)
  - [Tests and releases](#tests-and-releases)

## Install version 0.1.0

Choose one download for your computer. Quit any running copy before replacing it. The [checksums](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/SHA256SUMS) list the SHA-256 digest of each download.

| Computer | Download |
| --- | --- |
| OpenBSD 8.0, Intel or AMD 64-bit | [PrettyMusicPresenter-0.1.0-openbsd-8.0-amd64.tar.gz](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-openbsd-8.0-amd64.tar.gz) |
| FreeBSD 15, Intel or AMD 64-bit | [PrettyMusicPresenter-0.1.0-freebsd-15-amd64.tar.gz](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-freebsd-15-amd64.tar.gz) |
| Debian 13, Intel or AMD 64-bit | [PrettyMusicPresenter-0.1.0-debian-13-amd64.tar.gz](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-debian-13-amd64.tar.gz) |
| Mac with Apple silicon | [PrettyMusicPresenter-0.1.0-macos-arm64.dmg](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-macos-arm64.dmg) |
| Mac with an Intel processor | [PrettyMusicPresenter-0.1.0-macos-x86_64.dmg](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-macos-x86_64.dmg) |
| Windows 10 or 11, x64 | [PrettyMusicPresenter-0.1.0-windows-x64.zip](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-windows-x64.zip) |
| Source code | [PrettyMusicPresenter-0.1.0-source.tar.gz](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-source.tar.gz) |

### OpenBSD, FreeBSD and Linux

Follow the [installation instructions for your system](docs/unix.md). They list the Qt packages the app needs and explain how to run the included installer under your own account. On other Linux distributions, use the [source build instructions](docs/unix.md#build-from-source) with the equivalent packages from your distribution.

### Mac

Use **About This Mac** in the Apple menu to check the processor. Both downloads require macOS 14.4 or later. Open the disk image, drag **Pretty Music Presenter** to **Applications** and open the copy you just installed. The app has an ad hoc signature and has not been notarized by Apple. macOS may ask you to approve it under **System Settings → Privacy & Security**.

The app can follow Music and Spotify. If macOS asks for permission to control a player, that permission lets the app read song details and send the playback commands. The DJ appears in the menu bar.

For the optional browser extension, copy the disk image’s `extension` folder somewhere permanent before you eject the image. The helper is inside the installed app under `Contents/MacOS/prettymusicbridge`.

### Windows

Extract the entire ZIP archive to a permanent folder. Open **Pretty Music Presenter** and run `prettymusicpresenter.exe`. Leave the supporting files beside the program. If Windows reports a missing Visual C++ runtime, run the included Microsoft installer, `vc_redist.x64.exe`, and launch the app again. Windows may identify the app as an unrecognized publisher.

## Play your first song

Open the app and start a song. The panel should show the title and artist. Use the three buttons beneath the progress bar to go back, pause or resume, and advance to the next song. Each button asks your player to perform the action. The player decides which commands it accepts.

### Choose the player

Open the menu at the upper right of the panel and choose **Settings**. Under **General**, click **Find players** while the song is playing. Select the program in the **Player** list. The panel will wait for that program even when another starts playing. Choose **Follow the active player** to restore automatic selection.

The app reads the details each player publishes. A browser can report a video as music, and some players publish nothing. The [player guide](docs/players.md) explains the connections and the optional YouTube Music extension for Firefox, Chromium and Chrome. The downloads include the helper and the add-on. You can skip the instructions for compiling the helper.

### Use the panel and the tray icon

Right-click the panel or open the DJ’s tray menu for **Settings**, **Listening history** and **Quit Pretty Music Presenter**. On a Mac, use the menu bar. Hiding the panel leaves the app running and the history active. Quitting stops both.

**Launch the app again to recover a hidden panel or turn off click-through.** This also works on desktops without a tray. If the panel’s menu dots turn orange, choose **Read recent messages** to see what happened.

## Arrange the panel

Drag the panel to move it. Drag an edge to resize it. The panel menu offers **Always on top**, a position lock and **Click through**. With click-through on, the window underneath receives mouse clicks. The desktop controls window placement, stacking and taskbar entries. Some Wayland desktops let you drag the panel but choose its position again at the next login.

On KDE Plasma 6, the app asks the window manager to keep the panel out of the taskbar and apply your **Always on top** setting. You may briefly see a taskbar button when the panel opens. The [Unix guide](docs/unix.md#the-panel-on-kde-plasma) explains how the request works.

Open **Layout** and choose a short banner, a wide banner, a square or a detailed view. The square gives the cover most of the space. The detailed view adds the biography and listening statistics.

[![Square layout showing the DJ instead of a cover](docs/square.png)](docs/square.png)

[![Detailed layout with a short biography and listening statistics](docs/details.png)](docs/details.png)

### Save your own layout

1. Choose **Layout → Edit layout** from the panel menu. Outlines appear around the elements.
2. Drag an element to move it. Drag its lower right corner to resize it. For precise placement, use the four measurements in **Settings → Layout**.
3. Choose an element from the list to show or hide it, change its font or choose a color. For example, give **Country** some room in the banner by shortening **Album**.
4. Choose **Save as** and name the arrangement. Close Settings to remove the outlines. Your saved layout now appears in the panel menu.

The app remembers the current arrangement automatically. Loading another layout replaces that arrangement. Save any layout you want to keep by name first.

## Find a song you heard before

Open **Listening history** and type what you remember. You can combine an artist, a country and a genre, or narrow the dates to a particular weekend. Double-click a result to see its details. The panel keeps that song on display while the app continues to log new music. Choose **Return to the current song** to follow the player again.

Under **Settings → General**, set **Count a play after** to the number of seconds you consider a play. Zero counts every start. You can change that number later and the app recalculates the counts, keeping even the short listens. The [history guide](docs/history.md) explains how repeats, pauses and different recordings affect your totals.

## Build your music encyclopedia

The first time you hear a band, you can have the app look up where the musicians came from and how they got together. When another song by that band comes along, the app already has the biography. You can read the entire entry in **Song details** or keep it on the panel with **Keep this song on display**.

Open **Settings → Encyclopedia** to enable MusicBrainz, an AI provider, or both. Click **Save encyclopedia settings**. Use **Refresh music information** on the panel to look up the song already playing. **Edit music information** lets you write your own notes and protect corrections.

Both services start off. MusicBrainz receives the artist and title. Your chosen AI service also receives the album. An online provider may charge for each request. The daily limit counts attempts, including failed requests. The [encyclopedia guide](docs/encyclopedia.md) covers OpenAI, Anthropic, Google, local models and the information each receives.

## Look after your data

**Settings → General** shows the location of `music.sqlite`. Quit the app before copying that database and any adjacent files with the same name and a suffix. Keep the backup private. It contains the times you listened to each recording and the notes you saved. To restore it, quit the app, save the current database folder separately and put the backup back in its original location.

The app can download covers from addresses supplied by the player. To prevent those requests, clear **Allow the panel to download cover images over HTTPS** in General. You can still see locally supplied covers. The app does not record audio.

## About the Author

Alfredo Llaquet-Alsina is a BSD enthusiast and a writer. His literary work is freely available at [www.TheCrumbs.org](https://www.thecrumbs.org/).

## Nerd Section

### Build from source

Use [the source archive](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/download/v0.1.0/PrettyMusicPresenter-0.1.0-source.tar.gz) or a Git checkout. You need a C++17 compiler, CMake 3.18 or newer, Qt 6.4 or newer with Widgets, Network, SQL and its SQLite driver, and the development tools for your platform. On BSD and Linux you also need Qt D-Bus. See the [package lists and build commands](docs/unix.md#build-from-source).

On a Mac, install the Xcode command line tools and the desktop edition of Qt. On Windows, use Visual Studio 2022 or 2026 with the Desktop development with C++ workload, a current Windows SDK and the 64-bit MSVC build of Qt. The Windows media connection also needs C++20 support. In a terminal at the source folder, replace `QT_FOLDER` with the full path of the Qt installation containing the `bin` and `lib` folders.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="QT_FOLDER" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

The optional browser helper has [separate build instructions](docs/players.md#build-the-helper). Open the Mac app bundle in the build folder or run `build\Release\prettymusicpresenter.exe` on Windows with the Qt binaries on your search path. The release scripts also deploy the Qt libraries.

### How the parts work together

[Players](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/players.cpp) selects a stream and supplies its playback state. [The application](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/main.cpp) updates [the panel](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/panel.cpp) and [listening history](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/history.cpp) independently of online requests. [The encyclopedia](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/encyclopedia.cpp) keeps separate facts and protected edits in SQLite. A network reply for an earlier track goes into the database without replacing the current song on screen.

The [layout editor](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/src/appearance.cpp) stores each rectangle as a proportion of the area inside the panel margin. Resizing the panel moves the rectangles together. Qt saves layouts and preferences under the account’s **Pretty Apps** settings. The artwork cache uses up to 128 MiB.

### Tests and releases

The [test programs](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/tree/v0.1.0/tests) exercise song changes and controls, listening times and search, encyclopedia lookups with simulated responses, and the four panel layouts. Run `node extension/test.mjs` to check the add-on with a simulated browser. The [player guide](docs/players.md#testing-the-connections) covers tests with a real player.

The [manual release workflow](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/.github/workflows/release.yml) builds each package, checks the extracted or mounted copy and collects checksums. The [maintenance guide](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/blob/v0.1.0/BETTER_AGENTS.md) lists the files and the checks for each platform. The app is distributed under [GNU GPL version 3](LICENSE).
