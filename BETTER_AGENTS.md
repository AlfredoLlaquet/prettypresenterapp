In this file, the agents must maintain the change history, record the decisions made, keep an up-to-date map of all repository files explaining their purpose, explain the directives to be followed, and document how new decisions translate into new or updated directives and files. This documentation file can grow as much as convenience requires. At the same time, information about old decisions, functionalities, or actions that are no longer applicable and whose interest has become only historic may be erased.

# Maintaining Pretty Music Presenter™

## Version 0.1.0

This first version adds the floating music panel, five operating system connections, the optional YouTube Music extension, local listening history and a music encyclopedia.

- [Run 1](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51449436046) verified the first Unix packages. Both Macs passed the component tests. The Mac deployment program rejected a signing option. The corrected script signs the finished application and checks the signature on the mounted copy.
- [Run 2](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51451105394) identified a requirement for standard coroutines in the Windows media headers. Only the Windows core requires C++20. CMake selects the available Visual Studio toolchain.
- [Run 3](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51452196575) verified the updated packages on OpenBSD, FreeBSD Quarterly, Debian and Intel Mac. The startup check opens Settings, verifies the menu and renders both windows. The installers include the illustrations for the local README.
- [Run 4](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51452937365) verified the extracted Windows package. MSBuild uses the browser helper’s separate project in the extension folder.
- [Run 5](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51454966996) passed the Apple silicon tests on the mounted image. macOS still had the volume open when the build tried to detach it. The release script now gives macOS time to release the volume and uses the same eject command on both Macs.

On the OpenBSD 8.0 QEMU desktop the panel followed a test player through a pause, a resume, a song change and a return to the first song. SQLite and the history window agreed on three listens and two plays of the first song. The square panel and all three listens survived a restart with the installed package. The system’s GLib library printed warnings at process shutdown, with successful exit codes.

On FreeBSD 15.2 Quarterly with Qt 6.11.3, the installed browser helper sent a simulated YouTube Music song to the panel and returned the Next command. The listen survived installation of the revised release archive. Launching the installed app again recovered the hidden window.

On Debian 13 with KDE Plasma 6 running on Wayland, a simulated browser followed the same recording through five listens. A local test server received just one request for music information. The saved biography, genre and year survived restarts. KWin initially showed a second DJ in the taskbar. The app now waits for its first paint before requesting the change. KWin reported that the panel stayed out of the taskbar with **Always on top** both on and off. The tray icon remained available.

[Run 6](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51456697229) rebuilt the revised panel for FreeBSD, Debian, Windows and Intel Macs. A dependency download stopped the OpenBSD build. [Run 7](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51457237935) completed the OpenBSD package at the same revision. The individual Apple silicon job uses a different hosted image when the first machine is unavailable. Use the same source and package checks on both images.

The FreeBSD download from run 6 also passed a test on a fresh FreeBSD 15.2 Quarterly desktop with 100,000 simulated listens across 10,000 recordings. Playing one recording again raised its count from ten to eleven. Searching by title and artist returned the eleven dates, and the previous play excluded the current listen. On Debian the revised package supported dragging, resizing, the tray menu and recovery from click-through on a second launch.

The same FreeBSD session exposed a problem when quitting with listening history open. Rejecting the panel’s close event could leave the app running. The panel now accepts the event. The application stays active when someone closes just the panel because Qt’s automatic quit on the last window is disabled. The panel test checks closing, reopening and quitting with a second window open.

The queued Apple silicon jobs in runs 6 and [8](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51458687447) were canceled after the FreeBSD finding.

All six packages built and passed the component, startup and browser helper checks in [run 9](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51459540278). On FreeBSD 15.2, both quit commands closed the installed program with history still open. In each case the process exited with status zero and the listening time stopped changing. The database passed its integrity check with 100,004 entries. The test also covered adding facts, searching by country and genre, and leaving an older recording on display while the player moved on to the next song.

[Run 10](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51461351728) verified the eight downloads and the immutable [0.1.0 release](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/releases/tag/v0.1.0). The tagged source includes the same application, guides and release tools as the revision recording these results. Only this maintenance guide changed after publication.

## Design decisions

Pretty Music Presenter follows the naming pattern of Pretty Writer and Pretty Finder. The app introduces each song while the listener’s usual music player handles playback. The red-haired DJ identifies the app in the tray, the settings and the panel when no cover is available. The project uses GNU GPL version 3, the same license as Pretty Finder.

Qt 6 supplies the same panel and settings on all five systems. Keep desktop-specific playback code in the player connection. A tray menu and a second launch both provide access to the panel. This gives people a way back when their desktop has no tray or the panel ignores mouse clicks.

On Plasma, ask KWin to change only the panel belonging to the current process. The script accepts a process number and a Boolean. Keep song text and other external input out of the script. Unload the script after the request and leave KDE’s saved rules alone. Other desktops use Qt’s ordinary window options.

One local SQLite database keeps the listening history independent of network availability. The app logs every observed listen and calculates the play count using the current threshold. Changes to that threshold preserve the original listening times. The music encyclopedia grows on demand. A saved biography belongs to the artist, so a second recording by that artist can display it immediately.

MusicBrainz and AI lookups start disabled. AI requests have a daily limit of ten by default. Keep API keys out of the database. Manual changes take precedence over provider replies. Test requests with simulated services so a build requires no account or paid API calls.

## Decisions and working rules

- Build on OpenBSD and FreeBSD early. Keep Apple and Microsoft interfaces confined to their platforms. Use the QEMU desktops for normal BSD and Linux desktop tests. Use GitHub machines for Windows, macOS and the release process. The application requires neither a specific desktop nor a system service manager.
- Work on the working branch and advance the public default branch by fast-forward only after verification and publication. Use manual workflows. Keep upstream repositories read-only. Check the owner, branch and commit before a write.
- Favor performance, reliability, complete behavior and maintainable code. Reconsider earlier implementations when a better solution fits the request. Follow changes through the interface, persistence, installation, documentation and affected tests.
- Obtain decisions before starting unattended work. Show progress and relevant problems, allow cancellation where appropriate and keep operations independent. Preserve useful results immediately. Resume interrupted work where possible. Avoid repeating costly requests. Keep recoverable errors local to the affected item. Protect valuable data and require confirmation for consequential actions.
- Use ordinary American English throughout. Name the program, control, file or command the reader needs. Check the instructions against the actual interface. Keep internal deliberations private. Describe how to use, test and maintain the app. Write public release notes about shipped behavior.
- Keep the interface responsive. Follow one player at a time. Store listens independently of the threshold. Editing a catalog entry protects the checked fields across refreshes. The app can show a saved recording while continuing to observe the current one. Keep secrets and personal logs out of public diagnostics.
- Test the behavior affected by a change. Verify the actual installed files and any interactions that depend on the operating system. Preserve completed checks and avoid repeating unaffected work. Before a long unattended operation, save the current state, record what is pending and add the run number when available.
- The [README](README.md) contains installation and build instructions. Maintain its attribution, contents, author section and closing technical section. Keep pictures and direct download links current. Link to the release tag for source files the binary packages omit so the installed guides can reach them too.

## File map

| Path | Purpose |
| --- | --- |
| `AGENTS.md`, `BETTER_AGENTS.md` | Entry point, working rules, file map and verification record. |
| `README.md`, `LICENSE`, `.gitignore` | User guide, GNU GPL version 3 and exclusions for local builds. |
| `CMakeLists.txt`, `prettymusicpresenter.pro` | Build and test targets for CMake and an alternate qmake build on BSD and Linux. |
| `assets/presenter.png`, `assets/presenter.ico`, `assets/resources.qrc` | DJ portrait, Windows icon and embedded Qt resources. |
| `assets/bsd-first.svg` | [BSD first](https://github.com/AlfredoLlaquet/bsd-first) badge, CC0. |
| `src/main.cpp`, `src/model.h` | Startup, single instance, settings, artwork, application menus, and the shared recording, facts and statistics types. |
| `src/panel.h`, `src/panel.cpp`, `src/appearance.h`, `src/appearance.cpp` | Render the panel, handle input and save the editable layouts. |
| `src/plasma.h` | Ask KDE Plasma 6 to apply the panel’s taskbar and stacking choices after the first frame. |
| `src/players.h`, `src/players.cpp` | Listen for player reports and route controls to the selected source. |
| `src/history.h`, `src/history.cpp` | Time and save listens, compute totals and search the history. |
| `src/encyclopedia.h`, `src/encyclopedia.cpp` | Look up and edit music information, manage request limits and store facts. |
| `docs/banner.png`, `docs/details.png`, `docs/square.png` | Panel test captures using a fictional recording. |
| `docs/players.md`, `docs/history.md`, `docs/encyclopedia.md`, `docs/unix.md` | Player and extension setup, history, online services and Unix installation. |
| `extension/CMakeLists.txt`, `extension/prettymusicbridge.pro`, `extension/channel.h`, `extension/host.cpp` | Build and register the browser helper and connect to the desktop process. |
| `extension/addon/manifest.json`, `extension/addon/song.js`, `extension/addon/connection.js`, `extension/test.mjs` | Declare browser permissions, read the current YouTube Music song, relay messages and test the extension. |
| `tests/players_test.cpp`, `tests/history_test.cpp`, `tests/encyclopedia_test.cpp`, `tests/panel_test.cpp` | Simulate playback changes, exercise a temporary database and history window, simulate provider replies and render the panel. |
| `packaging/Info.plist.in`, `packaging/presenter.rc`, `packaging/prettymusicpresenter.desktop` | Mac application metadata, Windows icon binding and Unix launcher. |
| `packaging/mac.sh`, `packaging/windows.ps1`, `packaging/unix-release.sh` | Build, deploy and test the respective native downloads on clean release machines. |
| `.github/workflows/release.yml`, `packaging/assemble.sh` | Dispatch selected release jobs, verify artifact digests, assemble the source archive and prepare the release. |

## Verification and release

Use the build commands in the README. Set `PRESENTER_SCREENSHOTS` to an existing folder and run `panel_test` to capture all four layouts. The player test uses a real session bus on Unix and a test player. On Windows and Mac, also check a running native player separately. A simulated provider reply establishes request handling and retention. It cannot confirm that a provider account can access a model.

For an OpenBSD desktop with Qt 6 and the compiler file set installed, create a build folder next to `src`. Inside it run `qmake-qt6 ../prettymusicpresenter.pro` and `make -j2`. Use the same commands with `/usr/local/lib/qt6/bin/qmake` on FreeBSD. For a test use a separate build folder and append `TEST_PROGRAM=players_test` to the qmake command. Run `dbus-run-session -- ./players_test`. Start the main app inside a graphical login. Play a song, pause, resume, advance and verify the counts after a restart.

Run **Prepare the 0.1.0 downloads** manually at the commit to release. Use **all** to build the six downloads. Leave publication unchecked for a draft. Choose a single system to repair a failed job. The **all** and **macos** choices use the hosted Xcode 27 image for Apple silicon. The individual **macos-arm64** choice uses macOS 26 with the same Qt distribution. The **macos-x86_64** choice builds only the Intel image. For **assemble**, supply the numeric identifiers after `/actions/runs/` in the earlier run addresses, separated by spaces, newest first. To publish an existing draft, use the same revision and select **Publish the verified draft and verify immutable downloads**. The script rechecks the draft against the packages before publication. The script accepts only matching sources and packaging inputs from this repository. Check the tag target, download names and checksums before publishing. Verify the immutable release and compare downloaded files with the published SHA-256 list. Finally compare the public branch with the tested revision.
