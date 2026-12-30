# <a href="assets/presenter.png"><img align="right" src="assets/presenter.png" width="150" height="150" alt="The red-haired DJ in headphones"></a> Pretty Presenter™

Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**.

You know that song. You heard it last summer. Or was it the summer before? Pretty Presenter™ can tell you when you played it, who recorded it and what else you listened to that day.

Keep playing music in your usual application. A small panel on your desktop follows the song. You can make the panel as discreet as a single line above the taskbar or give it room for a record cover and a short history of the band. Your listening history and music encyclopedia work offline. To use them on several computers, connect Pretty Presenter™ to Google Drive or Proton Drive. Each computer keeps its own panel layout.

[![The wide banner with the DJ, song title, artist, album and playback controls](docs/banner.png)](docs/banner.png)

The illustrations use a fictional recording. When a player supplies a cover, it takes the DJ’s place.

<table><tr><td width="112"><a href="https://github.com/AlfredoLlaquet/bsd-first"><img src="assets/bsd-first.svg" width="88" alt="BSD first"></a></td><td>We build and test on BSD from the beginning. The same application runs on OpenBSD, FreeBSD, Linux, macOS and Windows.</td></tr></table>

## Contents

- [Install](#install)
  - [Install on FreeBSD](#install-on-freebsd)
  - [Install on OpenBSD](#install-on-openbsd)
  - [Install on Linux](#install-on-linux)
  - [Install on macOS](#install-on-macos)
  - [Install on Windows](#install-on-windows)
- [Update](#update)
  - [Register the updated browser helper](#register-the-updated-browser-helper)
  - [Update on FreeBSD](#update-on-freebsd)
  - [Update on OpenBSD](#update-on-openbsd)
  - [Update on Linux](#update-on-linux)
  - [Update on macOS](#update-on-macos)
  - [Update on Windows](#update-on-windows)
- [Uninstall](#uninstall)
- [Play your first song](#play-your-first-song)
  - [Choose the player](#choose-the-player)
  - [OpenBSD, FreeBSD and Linux](#openbsd-freebsd-and-linux)
  - [Windows](#windows)
  - [macOS](#macos)
  - [Use the panel and the tray icon](#use-the-panel-and-the-tray-icon)
- [Arrange the panel](#arrange-the-panel)
  - [Save your own layout](#save-your-own-layout)
- [Listening history](#listening-history)
  - [Find a song](#find-a-song)
  - [What counts as a play](#what-counts-as-a-play)
- [Music encyclopedia](#music-encyclopedia)
  - [Choose where to look](#choose-where-to-look)
    - [Connect an AI provider](#connect-an-ai-provider)
    - [Limit requests and check progress](#limit-requests-and-check-progress)
  - [Correct an entry](#correct-an-entry)
  - [Matching and recovery](#matching-and-recovery)
- [Cloud Storage](#cloud-storage)
  - [Where to put the connection files](#where-to-put-the-connection-files)
  - [Set up Google Drive](#set-up-google-drive)
  - [Set up Proton Drive](#set-up-proton-drive)
  - [Connect your computers](#connect-your-computers)
  - [Resolve different edits](#resolve-different-edits)
  - [Check progress and recover from interruptions](#check-progress-and-recover-from-interruptions)
  - [Disconnect or change drives](#disconnect-or-change-drives)
- [Optional extension for YouTube Music](#optional-extension-for-youtube-music)
  - [Locate the extension and the helper](#locate-the-extension-and-the-helper)
  - [Prepare the extension on Linux](#prepare-the-extension-on-linux)
  - [Firefox](#firefox)
  - [Chromium and Chrome](#chromium-and-chrome)
  - [Remove the browser connection](#remove-the-browser-connection)
- [Look after your data](#look-after-your-data)
- [About the Author](#about-the-author)
- [Nerd Section](#nerd-section)
  - [Verify a download](#verify-a-download)
  - [Build from source](#build-from-source)
    - [FreeBSD, OpenBSD and Linux](#freebsd-openbsd-and-linux)
    - [macOS and Windows](#macos-and-windows)
    - [Build the browser helper separately](#build-the-browser-helper-separately)
  - [How the parts work together](#how-the-parts-work-together)
  - [The panel on KDE Plasma](#the-panel-on-kde-plasma)
  - [Tests and releases](#tests-and-releases)
  - [Testing the connections](#testing-the-connections)
    - [How we check the downloads](#how-we-check-the-downloads)

## Install

Choose one download for **Pretty Presenter™ 0.4.0**. The first column takes you to the instructions for that system. The [release page](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/tag/v0.4.0) lists all the downloads. The [checksum list](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/SHA256SUMS) lets you [check your download](#verify-a-download).

| System | Compatibility | Download |
| --- | --- | --- |
| [FreeBSD 14](#install-on-freebsd) | 14.4 and later in the 14.x series, amd64 | [prettypresenter-0.4.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/prettypresenter-0.4.0-FreeBSD-14-amd64.pkg) (991 kB) |
| [FreeBSD 15](#install-on-freebsd) | 15.1 and later in the 15.x series, amd64 | [prettypresenter-0.4.0-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/prettypresenter-0.4.0-FreeBSD-15-amd64.pkg) (990 kB) |
| [OpenBSD](#install-on-openbsd) | 8.0, amd64 | [prettypresenter-0.4.0.tgz](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/prettypresenter-0.4.0.tgz) (2.02 MB) |
| [Linux](#install-on-linux) | x86_64 with Flatpak and the KDE 6.11 runtime | [PrettyPresenter-0.4.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/PrettyPresenter-0.4.0-Linux-x86_64.flatpak) (1.12 MB) |
| [macOS](#install-on-macos) | 14.4 or later, Apple silicon or Intel | [PrettyPresenter-0.4.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/PrettyPresenter-0.4.0-macOS-Universal.dmg) (32.51 MB) |
| [Windows](#install-on-windows) | Windows 10 version 1903 or later and Windows 11, x64 | [PrettyPresenter-0.4.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/PrettyPresenter-0.4.0-Windows-x64-Setup.exe) (20.53 MB) |

The abbreviations **amd64**, **x86_64** and **x64** all mean 64-bit Intel or AMD processors. To compile the app yourself, download the [source archive](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/prettypresenter-0.4.0.tar.xz) and follow [Build from source](#build-from-source).

After installation, open the panel menu and choose **Settings → General** to check the version. **Pretty Presenter™ Help** opens this illustrated guide offline.

### Install on FreeBSD

Open a terminal. Run `freebsd-version -u` to find your FreeBSD version and `uname -m` to check the processor. The first number in the FreeBSD version determines which package to download.

Open the download folder in a terminal. As root, run only the command for your system and review the dependencies that `pkg` proposes to install.

**FreeBSD 14.x**

```sh
pkg install ./prettypresenter-0.4.0-FreeBSD-14-amd64.pkg
```

**FreeBSD 15.x**

```sh
pkg install ./prettypresenter-0.4.0-FreeBSD-15-amd64.pkg
```

Return to your regular account. Choose **Pretty Presenter™** from the applications menu or run `prettypresenter` in a terminal on your desktop.

### Install on OpenBSD

The download is a binary package built with the OpenBSD ports system. You can install it directly. **Put the verified package in an otherwise empty folder.** The project distributes its own unsigned package. The following command trusts packages in that folder for this operation. Dependencies come from your usual OpenBSD mirror.

Open a terminal in that folder and run the command as root.

```sh
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add "$PWD/prettypresenter-0.4.0.tgz"
```

Return to your regular account and run `prettypresenter` in a terminal on your graphical desktop.

### Install on Linux

Install [Flatpak](https://flatpak.org/setup/) using your distribution’s software manager. Open a terminal in the folder containing the downloaded bundle. Run these commands as your regular account.

```sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user --bundle ./PrettyPresenter-0.4.0-Linux-x86_64.flatpak
```

Flatpak installs the application from the download and gets the shared KDE libraries from Flathub if necessary. You can use any desktop. Choose **Pretty Presenter™** from the applications menu or run `flatpak run org.thecrumbs.PrettyPresenter`.

The app can follow desktop media players, use the system tray and ask KDE to adjust the panel. It can read covers in your Music folder and in the desktop media art and VLC artwork caches. A player may supply a cover from a private folder the app cannot read. In that case the panel can show the DJ instead. The [YouTube Music extension](#optional-extension-for-youtube-music) takes a separate setup step.

### Install on macOS

Open the universal disk image in Finder. Drag **Pretty Presenter™** onto **Applications**, eject the image and open the installed copy. Both kinds of Mac use the same download.

The app has an ad hoc signature. Apple has not notarized it. If macOS cannot verify the developer, [verify the download](#verify-a-download) before deciding whether to use **Open Anyway** under **System Settings → Privacy & Security**. The DJ appears in the menu bar.

### Install on Windows

Double-click the downloaded `PrettyPresenter-0.4.0-Windows-x64-Setup.exe` installer in File Explorer. If Windows reports an unknown publisher, check the download before continuing. Setup installs Pretty Presenter™ for your account. Choose whether to add a desktop shortcut. Open **Pretty Presenter™** from **Start** when Setup finishes.

## Update

Quit Pretty Presenter™, [back up your data](#look-after-your-data) and download the newer package for your system from [GitHub Releases](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/latest). Check the package against the checksum list from that release. Keep your current installation in place. Afterward, check the new version in **Settings → General**.

**When upgrading from 0.3.0**, leave your Google Drive and Proton Drive connections in place. You can keep the same Google client, Proton Drive CLI and sign-in sessions. Finish any transfer in **Settings → Cloud Storage** before you quit the old version.

The app keeps your history and saved layouts. **Artist plays** takes the place of **Artist time** in your layouts. If you had both online services switched on, the app now uses the selected AI provider. Choose **Off** under **Provider** to use MusicBrainz again. Your saved music information stays in place.

If you use the YouTube Music extension, reload the updated extension to receive the year from the player. On Flatpak, [copy the updated extension first](#prepare-the-extension-on-linux). You can keep the browser registration from 0.3.0.

**When upgrading from 0.2.0**, finish any transfer in **Settings → Cloud Storage** before quitting. Install the new version using the instructions for your system below, then start Pretty Presenter™ under the same desktop account.

- **Local data.** The first launch moves the music database, automatic backups, settings, saved layouts and cached covers to the [Pretty Presenter™ data folder](#look-after-your-data). On a typical BSD desktop, the old database folder is `~/.local/share/Pretty Apps/Pretty Presenter`. The app checks the new copy before removing the old files. It removes empty folders and leaves unrelated files alone. If the app reports two different copies, keep a backup of each folder. With Pretty Presenter™ closed, move the copy you intend to set aside, including its database journals, to a separate location and reopen the app.
- **Google Drive and Proton Drive.** Keep your existing connection files and Proton Drive CLI. This update requires no new sign-in, client download or change to the files on your drive. After startup, check **Settings → Cloud Storage** for the last successful transfer.
- **Layouts.** Updated defaults replace unchanged defaults automatically. The app preserves your customizations and named layouts. If an older layout includes a field the app no longer recognizes, the app skips that field when opening the layout.
- **AI keys.** If your launcher supplies a key, add `PRETTYPRESENTER_` to the variable name in the launcher’s settings for Pretty Presenter™. For example, use `PRETTYPRESENTER_OPENAI_API_KEY` for OpenAI. Leave the variables other programs use alone. See [Connect an AI provider](#connect-an-ai-provider) for the other names. Restart Pretty Presenter™ after changing the launcher. Keys pasted into Settings work as before.
- **YouTube Music extension.** Register the new helper and reload the extension in each browser you use. Skip the following section if you use only a desktop player.

### Register the updated browser helper

Version 0.3.0 changed the browser connection name from `org.prettyapps.presenter` to `prettypresenterbridge`. Updating the desktop app alone leaves the browser using its old registration.

1. Close your YouTube Music tabs. After installing 0.4.0, [locate the extension and the helper](#locate-the-extension-and-the-helper). On Linux with Flatpak, repeat both [Linux setup commands](#prepare-the-extension-on-linux) to replace the extension files. Keep the terminal open.
2. In **Firefox**, run the [Firefox registration command](#firefox) for your system. In `about:debugging#/runtime/this-firefox`, reload **Pretty Presenter™ for YouTube Music**. If the extension is missing, choose **Load Temporary Add-on** and select the new `manifest.json`.
3. In **Chromium or Chrome**, open `chrome://extensions`, turn on **Developer mode**, reload the extension and copy its current identifier. If the folder moved, load the new folder first. Run the [registration command](#chromium-and-chrome) for your browser with that identifier.
4. Reopen YouTube Music, start a song and select **YouTube Music** in **Settings → General → Player**. Compare the panel’s title and time with the playback bar. Skip to the next song and check that the time starts again.

Registration removes the matching old entry after writing the new one. If you changed the helper’s location or the extension identifier, the old registration may remain. After checking that the new connection works, open the old `org.prettyapps.presenter.json` in a text editor. Remove the old file only if its path and extension identifier belong to the previous Pretty Presenter™ installation. Keep `prettypresenterbridge.json`.

| System | Where to find the old registration |
| --- | --- |
| BSD and Linux | Firefox uses `~/.mozilla/native-messaging-hosts/`. Chromium and Chrome use `~/.config/chromium/NativeMessagingHosts/` and `~/.config/google-chrome/NativeMessagingHosts/`. Substitute `$XDG_CONFIG_HOME` for `~/.config` if you set it. |
| macOS | Under `~/Library/Application Support/`, open `Mozilla/NativeMessagingHosts/`, `Chromium/NativeMessagingHosts/` or `Google/Chrome/NativeMessagingHosts/`. |
| Windows | Under `%LOCALAPPDATA%\prettypresenterbridge`, open `firefox`, `chromium` or `chrome`. In Registry Editor, under `HKEY_CURRENT_USER\Software`, open `Mozilla`, `Chromium` or `Google\Chrome`, then `NativeMessagingHosts`. Remove only the `org.prettyapps.presenter` key whose default value points to that old file. |

### Update on FreeBSD

Choose the package for the FreeBSD major version you’re running. In a terminal in the download folder, run `pkg install ./FILENAME` as root. Replace `FILENAME` with the full name of the new package. Review the proposed changes before confirming.

### Update on OpenBSD

Place the verified package in an empty folder, open a terminal there and run the following command as root. The asterisk matches the version number and `-r` replaces the installed package.

```sh
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add -r "$PWD"/prettypresenter-*.tgz
```

### Update on Linux

Open a terminal in the download folder. Run `flatpak install --user --bundle ./FILENAME` as the account that installed the app, replacing `FILENAME` with the newer bundle’s full name. Updating the shared libraries from Flathub leaves your GitHub copy of Pretty Presenter™ at its current version. If you use the optional extension, repeat [the Linux browser setup](#prepare-the-extension-on-linux) to refresh the add-on files, then reload the extension in your browser.

### Update on macOS

Open the new disk image. Drag Pretty Presenter™ to the folder where you installed the app, choose **Replace** and eject the image.

### Update on Windows

Run the new installer from the same Windows account. Keep the existing installation folder and finish Setup.

## Uninstall

If you use cloud storage, [disconnect the drive](#disconnect-or-change-drives) first. Uninstalling Pretty Presenter™ leaves the cloud folder in place. Quit Pretty Presenter™. If you use the optional extension, [remove the browser connection](#remove-the-browser-connection) first. Keep a [backup](#look-after-your-data) of any listening history or encyclopedia entries you want to retain.

- **FreeBSD** — Run `pkg delete prettypresenter` as root.
- **OpenBSD** — Run `pkg_delete prettypresenter` as root.
- **Linux** — Run `flatpak uninstall --user org.thecrumbs.PrettyPresenter` as the account that installed the bundle. Keep the application data when prompted if you want to use it again.
- **macOS** — Move **Pretty Presenter™** from **Applications** to the Trash.
- **Windows** — In **Settings → Apps**, open **Installed apps** on Windows 11 or **Apps & features** on Windows 10. Select **Pretty Presenter™** and choose **Uninstall**.

## Play your first song

Open the app and start a song. The panel should show the title and artist. Use the three buttons beneath the progress bar to go back, pause or resume, and advance to the next song. Each button asks your player to perform the action. The player decides which commands it accepts.

### Choose the player

Open the menu at the upper right of the panel and choose **Settings**. Under **General**, click **Find players** while the song is playing. Select the program in the **Player** list. The panel will wait for that program even when another starts playing. Choose **Follow the active player** to restore automatic selection.

The app follows one source at a time. In automatic mode, a playing source takes precedence over a paused one. If both are playing, the YouTube Music extension takes precedence. Among otherwise equal sources, the app stays with the current one. The panel controls and listening history follow the same selection.

Choose a particular player to keep another program from taking over the panel. If the selected player is closed, the app waits for it. To follow only the YouTube Music extension, choose **YouTube Music**. To follow a browser without the extension, choose the browser itself.

A browser can report a video or podcast as a song. The app cannot always tell the difference. It receives information from the player without recording or identifying sound. Missing artwork, times or artist names usually mean the source omitted those details. Previous, play or pause, and next are requests to that player. For example, an Internet radio station may ignore a request to skip a song.

### OpenBSD, FreeBSD and Linux

The player must support [MPRIS](https://specifications.freedesktop.org/mpris/latest/Player_Interface.html), the interface that lets desktop programs share playback details and controls. Run both programs in the same desktop session. If the player has a setting for MPRIS or desktop media controls, enable it.

If the panel stays empty, open a terminal on that desktop. If you have the optional `playerctl` utility, run `playerctl --list-all`. Then run `playerctl --all-players metadata` to see which titles the players are publishing. An empty list means the desktop session has no player visible to that utility. Starting a new, separate D-Bus session for just one of the two programs would leave them unable to see each other.

### Windows

The app reads [Windows media sessions](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager). A player must publish a session to appear in the list. Windows sometimes identifies an app by its package name. When a song changes, missing or delayed timing information can leave the progress bar behind the player.

### macOS

The app follows **Music** and **Spotify** through macOS automation. Start the player and play a track. Allow control of the player if macOS asks. To change that choice, open **System Settings → Privacy & Security → Automation**. The app reads available details from each running player. Spotify can provide an artwork address. The Music connection supplies text and timing information.

### Use the panel and the tray icon

Right-click the panel or open the DJ’s tray menu for **Settings**, **Listening history** and **Quit Pretty Presenter™**. On a Mac, use the menu bar. Hiding the panel leaves the app running and the history active. Quitting stops both.

Choose **About Pretty Presenter™** for the installed version, credits and project links. **View License** opens the full GNU General Public License. **Licenses** opens a list of notices for the app, its components and the BSD first badge. Type part of a topic’s name to narrow the list. You can read the notices offline.

**Launch the app again to recover a hidden panel or turn off click-through.** This also works on desktops without a tray. If the panel’s menu dots turn orange, choose **Read recent messages** to see what happened.

## Arrange the panel

Drag the panel to move it. Drag an edge to resize it. The panel menu offers **Always on top**, a position lock and **Click through**. With click-through on, the window underneath receives mouse clicks. The desktop controls window placement, stacking and taskbar entries. Some Wayland desktops let you drag the panel but choose its position again at the next login.

On KDE Plasma 6, the app asks the window manager to keep the panel out of the taskbar and apply your **Always on top** setting. You may briefly see a taskbar button when the panel opens. If the desktop declines the request, the panel uses the [ordinary window settings](#the-panel-on-kde-plasma).

Open **Layout** and choose **Short banner**, **Wide banner**, **Square**, **Detailed** or **Detailed banner**. The square gives the cover most of the space. The two detailed layouts add the biography and listening statistics. The 920 × 190 pixel **Detailed banner** puts the biography beside the song and the listening statistics along the bottom. Hold the pointer over a label that has been cut short to read the full text.

In both detailed layouts, the time field reserves enough space for the widest elapsed time and duration in the selected font. The year takes four digits. The genre gets the remaining width, including any extra room when you widen the panel. Empty fields give up their space. The year and genre stay put as the clock advances.

[![Square layout showing the DJ instead of a cover](docs/square.png)](docs/square.png)

[![Detailed layout with a short biography and listening statistics](docs/details.png)](docs/details.png)

[![The Detailed banner with the same information in two columns beside the cover](docs/detailed-banner.png)](docs/detailed-banner.png)

### Save your own layout

1. Choose **Layout → Edit layout** from the panel menu. Outlines appear around the elements.
2. Drag an element to move it. Drag its lower right corner to resize it. For precise placement, use the four measurements in **Settings → Layout**.
3. Choose an element from the list to show or hide it, change its font or choose a color. For example, give **Country** some room in the banner by shortening **Album**.
4. Choose **Save as** and name the arrangement. Close Settings to remove the outlines. Your saved layout now appears in the panel menu.

The app remembers the current arrangement automatically. Loading another layout replaces that arrangement. Save any layout you want to keep by name first.

## Listening history

Pretty Presenter™ starts a history entry when the player you’re following reports that a song is playing. The app keeps the entry even if you skip the song a second later. Pausing and resuming a song continues the same entry.

### Find a song

Open **Listening history**. The newest listens appear first. **Older** and **Newer** move through 100 entries at a time. Drag a column heading to move the column, or drag its edge to change its width.

Enter any combination of words from the title, artist, album, genre, country and either release year. For example, enter *Spain rock 1982* to find recordings whose details include all three terms. The search ignores capitalization. A recording can appear in the results as soon as the app learns a missing detail.

To find out what you heard last Saturday, check **From** and set both dates to last Saturday. The dates refer to the start of each listen in your current time zone. **Year** shows the recording’s first release year, or the album year when the recording year is unknown.

Select a row to see the totals for that recording across your entire history. Double-click the row or choose **Show song details** to inspect the recording. The panel keeps that song on display while the app logs new music. Choose **Return to the current song** to follow the player again. **Clear filters** returns to the complete list.

### What counts as a play

The play threshold is the minimum time a recording must play before it contributes to the play count. Choose **Settings → General → Count a play after** and enter a number of seconds. Set the threshold to zero to count every listen. A change applies to the whole history, so you can change your mind without losing any entries. Use **Counted plays** or **Below the play threshold** to see how the setting affects individual listens.

- **Time heard** shows the time the player reported playing, in hours, minutes and seconds. Pauses add no time. Skipping ahead by two minutes doesn’t add two minutes.
- **First play** and **Last play** use the start times of listens that met the threshold. For the recording playing now, **Previous play** excludes the current listen.
- **Artist total** counts plays across all songs by the same credited artist. The same threshold applies to past and future plays. You can also see the count in **Song details** and **Listening history**.

The app matches recordings by the artist, title and album the player supplies. Two albums with the same song get separate counts. Different versions with identical credits can share a count. Without an artist credit, the app leaves out the artist’s totals.

The app can recognize a repeat when the player reports the position advancing from the end of the song to the beginning. A player that omits its position can make repeated plays look like one long listen. The app can only count music it observes while running.

Pretty Presenter™ saves listening history in a local SQLite database even when you [connect a cloud drive](#cloud-storage). The app saves the start of a listen immediately and updates the elapsed time about every five seconds, when playback pauses, when the track changes and on a normal exit. If the computer loses power, the most recent few seconds can be missing. If the database is temporarily busy, the app keeps pending play records in memory and retries while running.

## Music encyclopedia

When a song starts, Pretty Presenter™ shows what the player supplied and what the app already knows. The app uses a genre or release year from the player when available. It can look up the rest while you listen. MusicBrainz and AI lookups start switched off. You can listen, keep a history and edit the encyclopedia without an account.

The app keeps separate entries for an artist, an album and a recording. Suppose you play three songs from one album. A biography you saved during the first song appears during the other two. You can correct the genre of just the third song. Read the complete entry in **Song details**. To keep it on screen, choose **Keep this song on display**.

### Choose where to look

Choose **Settings → Encyclopedia**. Choose MusicBrainz or an AI provider and click **Save encyclopedia settings**. The button becomes available when you make a change. Reverting all changes disables the button again. The app uses the new settings for subsequent songs. Use **Refresh music information** on the panel to look up the current recording immediately.

- **Look up recordings and artists on MusicBrainz** uses the [MusicBrainz catalog](https://musicbrainz.org/). A matching recording can supply the year of its first release. If the album also matches, the app can obtain its release year and a [Cover Art Archive](https://coverartarchive.org/) address. The artist’s entry can supply the country, year the group formed, genre and a link to a Wikimedia Commons picture.
- **Optional AI lookups** can supply missing facts, a short biography and the names of related artists. Choosing an AI provider clears and disables the MusicBrainz checkbox. This applies even when the AI provider cannot answer or you have reached your daily limit. Select **Off** to restore your previous MusicBrainz choice. AI providers can make mistakes, particularly with obscure recordings or artists who share a name.

MusicBrainz receives the artist and title. An AI provider also receives the album name. The app sends neither audio nor listening statistics to these services. It skips online lookups if the player omits the artist or title. A picture address may point to a separate website.

#### Connect an AI provider

Choose a provider. Check the **Model** field against the models available to your account. Paste an API key from the provider into **API key**, or have the program that launches the app supply the key in the environment variable listed below.

| Provider | API documentation | Environment variable |
| --- | --- | --- |
| OpenAI | [Responses](https://developers.openai.com/api/docs/guides/text) | `PRETTYPRESENTER_OPENAI_API_KEY` |
| Anthropic | [Messages](https://platform.claude.com/docs/en/build-with-claude/working-with-messages) | `PRETTYPRESENTER_ANTHROPIC_API_KEY` |
| Google | [Gemini](https://ai.google.dev/api/generate-content) | `PRETTYPRESENTER_GEMINI_API_KEY` |

The message under **API key** identifies the environment variable in use, a pasted key or a missing key. Only the provider can confirm whether a key works. A pasted key stays in memory for the current session. Changing providers and saving the settings discards that key. The app never saves the key to its settings, encyclopedia or activity log. If you set an environment variable, restart the app from an environment that includes it.

Only the three application-specific variables above supply keys to Pretty Presenter™. With Flatpak, set the variable in the environment of the desktop launcher or shell that starts `flatpak run org.thecrumbs.PrettyPresenter`. You can also paste the key in Settings for one session.

To use a model on your computer, start a server that accepts OpenAI-compatible chat completions. Select **Local server**, enter the model name your server recognizes and set **Local server port**. The app sends requests to `http://127.0.0.1:11434/v1/chat/completions` by default. It sends no API key. Check your server’s configuration if you need all processing to stay on your computer.

#### Limit requests and check progress

Providers may charge for API use. **Daily request limit** starts at ten and counts attempts across all AI providers on this computer under your account, including local requests and manual refreshes. The counter resets at local midnight. Set the limit to zero to stop AI requests. To cap the amount you spend in dollars, use the billing controls your provider offers. The price of individual requests can vary.

While the app looks up a missing biography, the biography area names the AI service. If a missing key, a request limit or a failed lookup prevents the app from fetching the biography, the explanation appears there too. Existing biographies and fields you deliberately left blank with **Keep** stay as you saved them.

The bottom of the encyclopedia tab shows the current operation, today’s AI request count and the number of tracks waiting. **Copy activity log** copies up to 250 recent messages from this session. **Cancel pending lookups** clears the queue and stops waiting for a response. A service may still process and charge for a request it has already received. New songs can start new lookups.

### Correct an entry

Open **Edit music information** for the recording you want to change. Editing a field checks **Keep** beside it. Click **Save** to protect that value from future lookups. You can even keep a field blank. To show the automatically obtained value again, clear **Keep** and save.

The recording and the album can have different release years. For example, a 1974 single might appear on a 1990 compilation. When the app knows only one year, it uses that year for both on the panel, in song details, in history and in searches. The editor shows the substitute year as a hint. The missing value stays blank in the database so a later lookup can supply it.

Enter a four-digit year. For a picture, supply an HTTPS address that points to the image. Fields for an unidentified artist or album stay out of the editor. When a track has no genre of its own, the panel can display the artist’s genre.

A manual refresh can replace automatic values, including ones from an earlier provider. It leaves checked fields alone. If the app already knows everything you want to keep, you can turn off both services without losing the saved information.

### Matching and recovery

The app matches the artist, album and title after trimming surrounding whitespace and normalizing Unicode. Capitalization matters. A spelling change can create another entry. Two artists with exactly the same credited name may share information. The MusicBrainz search compares the title, artist credit and, where available, duration. It prefers a match on the album and skips ambiguous credits involving several artists.

Successful lookups survive a restart. If MusicBrainz has no matching recording, the next automatic search for it can run after a week. If MusicBrainz is busy or the connection fails, the app retries in the background. It waits longer after repeated failures and respects any delay MusicBrainz requests. Pending searches survive a restart and wait while MusicBrainz is turned off. The Encyclopedia tab lists pending requests, successes, recoveries, failures and searches without a match. **Cancel pending lookups** also clears saved searches.

An unsuccessful AI request counts toward your daily limit. A later play can still fill missing fields. To try again immediately, choose **Refresh music information**. If the service rejected a key or a model name, correct the settings first. If you reached the provider’s quota, check your account with the provider.

## Cloud Storage

**This computer only** is the default. To share music data, open **Settings → Cloud Storage** on each computer. Choose one drive for all of them. Google Drive works on all five systems. Proton Drive is available on FreeBSD, Linux, macOS and Windows.

The drive holds a copy of the listening history and music encyclopedia, including listening times, player names, facts, notes, image addresses and your corrections. Each computer keeps its own layouts, colors, fonts, panel position, playback preferences, play threshold, lookup settings, daily request count, passwords, API keys and artwork cache. Pretty Presenter™ never uploads the audio. The same listening history can produce different play counts if you set different thresholds.

Keep the cloud folder private. Anyone who can read the stored databases can learn what you listened to and when. Pretty Presenter™ relies on the protection your drive provides. Keep a separate [backup](#look-after-your-data) before a major change.

### Where to put the connection files

Create the tools folder for your system if necessary. Only your account should be able to change its contents. On BSD, Linux and macOS, `~` means your home folder. On Windows, paste the path into the address bar in File Explorer.

| System | Tools folder |
| --- | --- |
| FreeBSD, OpenBSD or Linux installed from source | `~/.local/share/prettypresenter/tools` |
| Linux Flatpak | `~/.var/app/org.thecrumbs.PrettyPresenter/data/prettypresenter/tools` |
| macOS | `~/Library/Application Support/prettypresenter/tools` |
| Windows | `%LOCALAPPDATA%\prettypresenter\tools` |

If you set `XDG_DATA_HOME` on BSD or Linux outside Flatpak, use `$XDG_DATA_HOME/prettypresenter/tools`.

### Set up Google Drive

Create one Google desktop client for Pretty Presenter™. The client identifies the application to Google. Each computer uses the same client and signs in separately. Pretty Presenter™ asks for [permission to work with files it creates or that you make available to the app](https://developers.google.com/workspace/drive/api/guides/api-specific-auth). Let Pretty Presenter™ create its own folder. A folder you created yourself in the Drive website may be invisible to the app.

1. In the [Google Cloud console](https://console.cloud.google.com/), create a project for Pretty Presenter™. Under **APIs & Services → Library**, find **Google Drive API** and click **Enable**.
2. Open **Google Auth Platform → Branding**. If Google displays **Get started**, click it, enter an application name and supply your email address. For a personal account choose **External**. Under **Audience**, add your Google account to **Test users** while the project is in **Testing**.
3. Under **Data Access**, add the scope `https://www.googleapis.com/auth/drive.file` and save. This is the permission Google shows when you connect.
4. Under **Clients**, click **Create client**, select **Desktop app**, give the client a name and click **Create**. Download the JSON file. Rename the download `google-client.json` and put a copy in the [tools folder](#where-to-put-the-connection-files) on each computer. Keep that file private and leave it in place.
5. [Connect your computers](#connect-your-computers). In the browser, check the project name and the account before granting access. For an external project in **Testing**, [Google’s permission to renew the sign-in expires after seven days](https://developers.google.com/identity/protocols/oauth2#expiration). Use **Connect…** to sign in again when prompted.

### Set up Proton Drive

Download [Proton Drive CLI](https://proton.me/download/drive/cli/index.html) for your operating system and processor. Pretty Presenter™ uses the commands and file information provided by version 0.9.0. Put the program in the [tools folder](#where-to-put-the-connection-files). Its name is `proton-drive.exe` on Windows and `proton-drive` elsewhere. On FreeBSD, macOS and Linux, open a terminal in that folder and run `chmod u+x proton-drive`.

Outside Flatpak, Pretty Presenter™ also looks in the program search path and, on Unix systems, in `/usr/local/bin` and `/opt/homebrew/bin`. For Flatpak put the Linux program in the tools folder inside the sandbox.

Unlock the password store that Proton uses to remember your sign-in. [Proton’s setup guide](https://developer.proton.me/drive-cli/guides/get-started) covers macOS Keychain, Windows Credential Manager and Linux keyrings. On Linux and FreeBSD, the desktop needs an unlocked password store that provides the Secret Service interface. On FreeBSD, install `libsecret` and a compatible keyring. For example, as root run `pkg install libsecret gnome-keyring`, then sign in to the desktop and unlock the keyring.

[Connect your computers](#connect-your-computers). Pretty Presenter™ uses the account already signed in through Proton Drive CLI. If the program needs a new sign-in, follow the instructions in your browser. Pretty Presenter™ gives commands it starts their own [cache and log folder](https://developer.proton.me/drive-cli/guides/environment-variables) under `prettypresenter/cache/proton-drive`. Proton continues to manage the session in your credential store.

### Connect your computers

1. Start on the computer with the history you want to share. In **Settings → Cloud Storage**, choose your **Storage provider**. Leave **Cloud folder** set to **Pretty Presenter** or enter a folder name such as `Music/Pretty Presenter`. The path starts in **My Drive** on Google or **My files** on Proton.
2. Click **Connect…** and complete any sign-in. If the folder is missing, check the account and name before clicking **Create folder**. Wait for the first successful synchronization.
3. On the next computer, choose the same service, account and folder. If the app offers to create the folder again, click **Cancel** and check those three choices. For Google, also check that both computers use the same `google-client.json`.
4. An empty computer receives the music from the drive. An empty folder receives a copy from the computer. When both already have music, choose how to proceed.

| Choice | What happens |
| --- | --- |
| **Merge both databases** | Keeps the listens from both computers and combines the encyclopedia entries. Use this for independently collected histories. |
| **Use the database on this computer** | Click **Replace the cloud database** to start a new cloud copy. Other computers stop synchronizing until you reconnect them. |
| **Use the database on the cloud drive** | Close any music information editors. Click **Replace this computer’s database** to replace the local history and encyclopedia with the drive’s copy. |

Before a merge or replacement, the app saves a backup of the data about to change in the `backups` folder beside `music.sqlite`. The activity log gives the path. Close the other copies of Pretty Presenter™ before deliberately replacing the cloud database so they cannot submit a last-minute change to the earlier copy.

**If you copied the same history to two computers before upgrading to 0.2.0**, connect the first computer, then use the database on the cloud drive on the second computer if its history is identical. Older copies lack shared identifiers for individual listens. Merging them can count the same listens twice. If either computer has unique listens, back up both copies before deciding which records to keep.

### Resolve different edits

When you edit different fields on two computers, Pretty Presenter™ keeps both changes. If you make different corrections to the same field before the computers synchronize, open **Review conflicting edits** in **Cloud Storage**. Select the field, select a version and click **Keep selected version**. The next synchronization shares your decision. Keeping a blank field prevents a lookup from filling it. Clearing **Keep** lets the automatic value appear again. You can close the review window and decide later.

### Check progress and recover from interruptions

By default, the app synchronizes at startup, every five minutes and when you quit. Set **Synchronize every** to a value from 1 to 1,440 minutes. You can turn the startup and exit attempts off separately. At startup, a movable window shows the current operation and elapsed time. You can open other windows and listen to music while the app synchronizes. You can quit once the transfer ends.

When you quit, the app saves the last listen and checks for unfinished transfers and changes to upload. If there is work to do, the same progress window stays open until the drive confirms the transfer. Neither the startup nor the exit transfer can be canceled or dismissed. If the drive remains unreachable after two retries, the app reports the failure and keeps the saved changes on this computer. Check **Settings → Cloud Storage** before relying on another computer to have those changes.

You can keep listening without a connection. After a temporary failure the app normally retries in one minute. It remembers completed downloads and checks for an upload whose confirmation never arrived. If a sign-in expires, the account changes or the original folder disappears, automatic transfers stop. Check the activity log and click **Connect…** when the account and folder are ready.

**Pause automatic synchronization** leaves **Synchronize Now** available. For a transfer started manually or on a schedule, **Cancel** stops the current attempt or dismisses a pending choice. Changes already saved remain in place. Clear **Auto-scroll** to read earlier messages while a transfer continues. **Copy activity log** copies the displayed log, which holds up to 500 lines. Check for private details, including backup paths, before sharing the log.

### Disconnect or change drives

Click **Disconnect** to stop sharing changes. Both copies remain available. To switch services, finish synchronizing first, disconnect, then connect to the new drive on each computer. Disconnecting leaves the provider’s sign-in available. On a computer you are retiring, revoke the Google application’s access in your Google account or sign out of Proton Drive CLI. Signing out of that program affects other applications using its session.

## Optional extension for YouTube Music

Install the extension only if you want to follow YouTube Music directly in Firefox, Chromium or Chrome. The extension requires a small program called `prettypresenterbridge`. The browser starts a copy of that program for each YouTube Music tab. It carries the song details and playback commands between the tab and the desktop app.

The extension reads the current title, artists, album, year when shown, video identifier, artwork address, playback position, duration and pause state on `music.youtube.com`. It reads elapsed time and duration from the song’s playback bar. During gapless playback the browser’s media clock can span several songs. The extension leaves unavailable times blank until the bar updates. It skips private tabs and suppresses updates for ads marked by the site's video player. The browser's own media session is independent and can still supply information in automatic mode. The extension sends its details to the local app. The app's history, artwork and optional online lookup settings apply there.

### Locate the extension and the helper

The downloads include the extension and a program called `prettypresenterbridge`. On Linux, follow [Prepare the extension on Linux](#prepare-the-extension-on-linux). On the other systems, locate the add-on folder and open a terminal in the helper folder. Use your regular desktop account.

| System | Add-on folder | Helper folder |
| --- | --- | --- |
| FreeBSD and OpenBSD | `/usr/local/share/prettypresenter/extension/addon` | `/usr/local/bin` |
| macOS | `/Applications/Pretty Presenter.app/Contents/Resources/extension/addon` | `/Applications/Pretty Presenter.app/Contents/MacOS` |
| Windows | `%LOCALAPPDATA%\Programs\Pretty Presenter\extension\addon` | `%LOCALAPPDATA%\Programs\Pretty Presenter` |

On a Mac, press **Command+Shift+G** in the file chooser to enter the full path. In Windows File Explorer, paste the helper folder path into the address bar and press **Enter**. In that folder, type `powershell` in the address bar and press **Enter**. If you installed the program elsewhere, use that location instead.

### Prepare the extension on Linux

Use a browser installed directly on the system. A separately sandboxed browser may block the helper. Install Python 3.8 or later with your distribution’s software manager if necessary. In a terminal, run the following commands as the account that installed the Flatpak.

```sh
setup="$(flatpak info --user --show-location org.thecrumbs.PrettyPresenter)/files/share/prettypresenter/browser.py"
python3 "$setup" addon
```

The second command copies the extension to a permanent folder and prints the path. Keep this terminal open for registration. If you open another terminal, repeat the first command to set `setup` there.

### Firefox

1. Register the connection with the command for your system in the table below.
2. Open `about:debugging#/runtime/this-firefox` in Firefox. Choose **Load Temporary Add-on**, open the add-on folder and select `manifest.json`.
3. Reload the YouTube Music tab. Start a song and select **YouTube Music** in the desktop app. The panel should show the title and control the tab.
4. Firefox removes a temporary extension when the browser exits. Repeat steps 2 and 3 when you reopen Firefox. The registration stays in place.

| System | Command |
| --- | --- |
| FreeBSD, OpenBSD and macOS | `./prettypresenterbridge --register firefox` |
| Windows PowerShell | `.\prettypresenterbridge.exe --register firefox` |
| Linux | `python3 "$setup" firefox` |

### Chromium and Chrome

1. Open `chrome://extensions`. Enable **Developer mode**, choose **Load unpacked** and select the add-on folder. Copy the 32-letter identifier the browser assigns to the extension.
2. Run the command for your system below, replacing `EXTENSION_ID` with the identifier you copied. For Google Chrome, replace `chromium` with `chrome`.
3. Reload the YouTube Music tab, start a song and select **YouTube Music** in Pretty Presenter™. If you move the add-on folder, check the identifier again and repeat registration if it changed.

| System | Command |
| --- | --- |
| FreeBSD, OpenBSD and macOS | `./prettypresenterbridge --register chromium EXTENSION_ID` |
| Windows PowerShell | `.\prettypresenterbridge.exe --register chromium EXTENSION_ID` |
| Linux | `python3 "$setup" chromium EXTENSION_ID` |

### Remove the browser connection

Remove the extension in your browser and close its YouTube Music tabs. On Linux, set `setup` as in [Prepare the extension on Linux](#prepare-the-extension-on-linux), then run `python3 "$setup" remove` before uninstalling Pretty Presenter™.

On the other systems the registration command prints the path to `prettypresenterbridge.json`. On Windows it also prints the registry key that points to that file. Keep those paths. To remove the registration, delete only the settings file for that browser and, on Windows, its corresponding `prettypresenterbridge` registry key.

If a browser cannot start the helper, check the browser’s extension errors and make sure both programs run under the same desktop account. If you move the helper, register the new copy.

## Look after your data

**Settings → General** shows the location of `music.sqlite`. In the same folder, `settings.ini` contains preferences and layouts, `backups` holds automatic database copies and `cache` holds downloaded covers and the Proton Drive cache. The `tools` and `google-session` folders contain private connection files. Keep those files on their own computer.

| System | Pretty Presenter™ data folder |
| --- | --- |
| BSD or Linux installed from source | `~/.local/share/prettypresenter` or `$XDG_DATA_HOME/prettypresenter` |
| Linux Flatpak | `~/.var/app/org.thecrumbs.PrettyPresenter/data/prettypresenter` |
| macOS | `~/Library/Application Support/prettypresenter` |
| Windows | `%LOCALAPPDATA%\prettypresenter` |

The browser keeps its registration in its own settings. The Flatpak setup script places the add-on and launcher in `~/.local/share/prettypresenter` so the browser can start them outside the sandbox.

**Backing up your music.** If you use cloud storage, disconnect before restoring a backup. Quit the app before copying that database and any adjacent files with the same name and a suffix. Keep the backup private. It contains the times you listened to each recording and the notes you saved. To restore it, quit the app, save the current database folder separately and put the backup back in its original location.

To restore an automatic backup, move the current `music.sqlite` and any accompanying `music.sqlite-wal` and `music.sqlite-shm` files to a separate safe folder while the app is closed. Copy the chosen backup to the original database folder and name the copy `music.sqlite`. A `computer-` backup preserves the local database. A `drive-` backup contains the music assembled from the drive before replacement. Reopen Pretty Presenter™ and check your history before connecting again. Leave the individual transfer files in the cloud folder alone.

The app can download covers from addresses supplied by the player. To prevent those requests, clear **Allow the panel to download cover images over HTTPS** in General. You can still see locally supplied covers. The app does not record audio.

## About the Author

Alfredo Llaquet-Alsina is a BSD enthusiast and a writer. His literary work is freely available at [www.TheCrumbs.org](https://www.thecrumbs.org/).

## Nerd Section

### Verify a download

Download [SHA256SUMS](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/SHA256SUMS) from the same release as your installer. Open a terminal in the download folder. Replace `FILENAME` with the name of the download. Compare the 64 hexadecimal digits from your command with the digits beside that name in `SHA256SUMS`. If they differ, discard the download.

| System | Command |
| --- | --- |
| FreeBSD and OpenBSD | `sha256 FILENAME` |
| Linux | `sha256sum FILENAME` |
| macOS | `shasum -a 256 FILENAME` |
| Windows PowerShell | `Get-FileHash -Algorithm SHA256 FILENAME` |

GitHub signs a [build record](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/PrettyPresenter-build.sigstore.json) for the packages, source archive and checksum list. With the GitHub command line program installed, you can verify your download against that record. Save the record in the download folder and run the following command there.

```sh
gh attestation verify FILENAME --repo AlfredoLlaquet/prettypresenterapp --bundle PrettyPresenter-build.sigstore.json
```

### Build from source

Extract the [source archive](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/download/v0.4.0/prettypresenter-0.4.0.tar.xz) or check out the [tagged source](https://github.com/AlfredoLlaquet/prettypresenterapp/tree/v0.4.0). Use a C++17 compiler, CMake 3.18 or newer, Qt 6.4 or newer with Widgets, Network, SQL and its SQLite driver. The Windows media connection also requires C++20. The BSD and Linux builds use Qt D-Bus.

#### FreeBSD, OpenBSD and Linux

Install the tools and libraries as root. On OpenBSD, the compiler and X Window System file sets must be installed. For other Linux distributions, use the packages corresponding to the Debian example.

| System | Command |
| --- | --- |
| FreeBSD | `pkg install cmake-core ninja pkgconf qt6-base qt6-base_sqldriver-sqlite dbus` |
| OpenBSD | `pkg_add cmake-core ninja qt6-qtbase dbus` |
| Debian 13 | `apt update` followed by `apt install build-essential cmake ninja-build pkg-config qt6-base-dev qt6-qpa-plugins qt6-wayland libqt6sql6-sqlite dbus-daemon dbus-bin` |

Return to your regular account. In a terminal, open the folder containing `CMakeLists.txt` and run the following commands.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH='/usr/local;/usr/X11R6'
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/prettypresenter
```

The build includes the browser helper. Tests use an offscreen display for the interface and a private D-Bus session for playback.

#### macOS and Windows

On a Mac, install the Xcode command line tools and the desktop edition of Qt. On Windows, use Visual Studio 2022 or 2026 with the Desktop development with C++ workload, a current Windows SDK and the 64-bit MSVC build of Qt. In a terminal at the source folder, replace `QT_FOLDER` with the full path of the Qt installation containing the `bin` and `lib` folders.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="QT_FOLDER" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

Open the Mac app bundle in the build folder or run `build\Release\prettypresenter.exe` on Windows with the Qt binaries on your search path. The release scripts also deploy the Qt libraries.

#### Build the browser helper separately

After configuring the app with CMake, open a terminal in the source folder. On Windows with Visual Studio, use a Developer PowerShell window and run `MSBuild build\extension\prettypresenterbridge.vcxproj /p:Configuration=Release /p:Platform=x64`. On other systems, use the CMake command below. If your build folder is called `build`, run the following command. Substitute your own build folder if you chose a different name.

```sh
cmake --build build --config Release --target prettypresenterbridge
```

Look in `build/extension`, or in `build/extension/Release` for a build with several configurations. On Windows the filename ends in `.exe`. You can also build just the helper with Qt 6 and qmake. From the source folder on BSD, use the Qt 6 qmake command installed on your system in place of `qmake6` if necessary.

```sh
mkdir bridge-build
cd bridge-build
qmake6 ../extension/prettypresenterbridge.pro
make
```

Keep the helper somewhere permanent. The browser will use the full path of the copy you register. The helper needs the Qt 6 Core and Network libraries available when the browser starts it. On Windows you can put the helper beside the desktop executable and its Qt libraries.

### How the parts work together

[Players](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/players.cpp) selects a stream and supplies its playback state. [The application](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/main.cpp) updates [the panel](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/panel.cpp) and [listening history](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/history.cpp) independently of online requests. [The encyclopedia](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/encyclopedia.cpp) keeps separate facts and protected edits in SQLite. A network reply for an earlier track goes into the database without replacing the current song on screen.

The [layout editor](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/appearance.cpp) stores each rectangle as a proportion of the area inside the panel margin. Resizing the panel moves the rectangles together. The [storage code](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/storage.cpp) opens the app’s own settings file with fallback to organization and system settings disabled. The artwork cache uses up to 128 MiB.

[The history component](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/history.cpp) keeps the player and start time for each listen in `history_play`, the recording’s credits and searchable details in `history_recording`, and the artist’s country in `history_artist`. Timestamps use milliseconds since January 1, 1970, at midnight UTC. A separate clock measures elapsed time. The app allows a brief interruption in player reports and limits the time it credits after an unusually long gap.

The app shares its SQLite connection with listening history. The `catalog_entries` table keeps downloaded facts and manual edits in separate columns. The `catalog_usage` table counts daily AI requests. The `catalog_pending` table keeps MusicBrainz searches and their retry times on this computer. The [encyclopedia implementation](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/encyclopedia.cpp) reads the latest edits again before committing a network reply. It spaces MusicBrainz requests at least 1.1 seconds apart and identifies the application in the request header.

[Cloud Storage](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/cloudcontroller.cpp) runs transfers on a worker thread with its own SQLite connection. [The transfer engine](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/cloudsync.cpp) creates independent SQLite files containing the music tables needed for a complete copy or a set of changes. Each filename includes a generation, a random identifier and a SHA-256 checksum. The live database and its journal stay on the computer. Replacing the cloud database starts a new generation. Older generations can remain on the drive.

[The database code](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/musicreplica.cpp) gives each listen a permanent identifier. More time on the same listen updates that record. Two computers can start the same recording at the same instant and still contribute two listens. The app verifies each incoming file and applies the music and the record of received files together in a transaction. It periodically combines changes into a verified complete copy before moving the earlier files it included to the drive’s trash. It leaves concurrent additions alone.

[Google sign-in](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/cloudlogin.cpp) uses a browser, a temporary listener on this computer and a one-time proof key. The local sign-in file is `google-session/desktop.json` beside the `tools` folder. Keep it private. [Google Drive transfers](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/cloudgoogle.cpp) use the Drive API directly. [Proton Drive transfers](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/cloudprovider.cpp) use the installed command-line program. Each connection checks the identity of both the account and the folder before exchanging music.

### The panel on KDE Plasma

On Plasma 6, Pretty Presenter™ asks KWin, the KDE window manager, to run a short [script](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/src/plasma.h) over the desktop’s D-Bus connection. It identifies the panel by its title and the application’s process number. The Flatpak uses its desktop identifier instead of the process number. The script hides the taskbar button and applies **Always on top**. The app unloads the script and removes the temporary copy. Your saved KDE window rules stay as you left them.

When the script cannot run, Qt requests the normal tool window settings. The desktop may keep a taskbar button or choose the stacking order.

### Tests and releases

The [storage test](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/tests/storage_test.cpp) checks upgrades, conflicting databases, interrupted copies, locked files and the preservation of other applications’ data.

The [panel test](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/tests/panel_test.cpp) renders the five layouts and checks layout upgrades, time and genre widths, clipped labels, playback controls and closing the panel.

[The history test](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/tests/history_test.cpp) uses a temporary database and a simulated clock. It exercises pauses, seeks, repeats, late album credits, changes to the threshold, reopening the database, and the search and navigation controls in the history window. Its CTest name is `history`.

The [encyclopedia test](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/tests/encyclopedia_test.cpp) uses a temporary database and simulated replies for all five services, including the local server. It exercises matching, credential handling, protected corrections, usage limits and recovery across restarts. It makes no requests to external services.

The four cloud tests run without a personal account. `cloudprovider` simulates Google replies and, on supported Unix systems, Proton commands. `musicreplica` checks how records, corrections and competing changes combine. `cloudsync` simulates several computers using a drive, including interruption, restart, backup and replacement. `cloudcontroller` exercises the settings, automatic transfers, cancellation and conflict review. A simulated slow drive checks that the startup and exit windows resist cancellation, uploads can take longer than five seconds and a late change gets a second transfer.

### Testing the connections

With Node.js 18 or newer, run `node extension/test.mjs` from the source folder. This checks the extension against a simulated player bar and browser connection. Changes to the live website can affect the extension, so check an actual tab after installation.

The `players_test` executable checks the local connection. On BSD and Linux it also starts a second process that publishes two songs through MPRIS. Run the test in an isolated D-Bus session. For an additional round trip through the browser helper, run the following command from a CMake build folder that contains both programs.

```sh
dbus-run-session -- ./players_test --bridge "$PWD/extension/prettypresenterbridge"
```

On macOS and Windows, omit `dbus-run-session --` and use the paths to the two executables. With either native player open, check the title, artist, pause state, song changes and controls against the player itself. The simulated connection cannot verify those programs.

#### How we check the downloads

The [release workflow](https://github.com/AlfredoLlaquet/prettypresenterapp/blob/v0.4.0/.github/workflows/release.yml) builds the packages and checks the installed programs on separate machines. The FreeBSD jobs build with the Quarterly package catalog and install the same download with Quarterly and Latest. OpenBSD builds a native package from a local port. The Linux tests check that a player and a browser helper can communicate with the Flatpak. The Mac jobs install the same image on Intel and Apple silicon. The Windows test installs the application for one account and removes it afterward.

The `--smoke-test` option opens a temporary database, renders the panel and all five Settings tabs at the minimum window size, checks About and the license reader and opens the illustrated guide. The release job compares each download with its SHA-256 checksum and verifies GitHub’s signed build record.

Pretty Presenter™ is distributed under the [GNU General Public License, version 3](LICENSE).
