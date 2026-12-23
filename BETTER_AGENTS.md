In this file, the agents must maintain the change history, record the decisions made, keep an up-to-date map of all repository files explaining their purpose, explain the directives to be followed, and document how new decisions translate into new or updated directives and files. This documentation file can grow as much as convenience requires. At the same time, information about old decisions, functionalities, or actions that are no longer applicable and whose interest has become only historic may be erased.

# Maintaining Pretty Music Presenter™

## Current work

Version 0.1.0 adds the desktop panel, playback connections, browser extension, SQLite history, music encyclopedia, installers and tests. [Run 1](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51449436046) built, installed and verified OpenBSD, FreeBSD Quarterly and Debian. All four tests passed on both Mac processors. The Mac deployment tool rejected a signing option, so the script now uses its default behavior before signing the finished app. The Windows builder has Visual Studio 2026. [Run 2](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51451105394) found the toolchain but the Windows media headers required standard coroutines. Only the Windows core now requires C++20.

On the OpenBSD 8.0 QEMU desktop the panel followed a test player through a pause, a resume, a song change and a return to the first song. SQLite and the history window agreed on three listens and two plays of the first song. After installing the packaged app, the saved square panel and all three listens survived a restart. The system’s GLib library printed warnings at process shutdown, with successful exit codes. The FreeBSD package started on FreeBSD 15.2 Quarterly with Qt 6.11.3. The Linux development build passed startup, panel, history and encyclopedia checks. The browser test passed.

The app now populates its menu before handing it to the desktop. The installed startup check opens Settings, verifies the menu and renders both windows. All installers include the illustrations used by the local README. [Run 3](https://github.com/AlfredoLlaquet/prettymusicpresenterapp/actions/runs/51452196575) verified the updated packages on OpenBSD, Debian and Intel Mac. Check the Apple silicon Mac and FreeBSD when the run finishes. Windows compiled the app but looked for the separate browser helper in the main solution. Use MSBuild with the helper’s own project path. Dispatch only Windows. Combine that run with run 3 for the draft, then check the draft and publish. The FreeBSD desktop displayed a simulated YouTube Music song from the installed helper, stored a single listen and sent Next back to the helper. Test the final FreeBSD and Linux downloads. Only one job may assemble a release at a time. No tag has been published.

## Decisions and working rules

- Build on OpenBSD and FreeBSD early. Keep Apple and Microsoft interfaces confined to their platforms. Use the QEMU desktops for normal BSD and Linux desktop tests. Use GitHub machines for Windows, macOS and the release process. The application requires neither a specific desktop nor a system service manager.
- Work on the working branch and advance the public default branch by fast-forward only after verification and publication. Use manual workflows. Keep upstream repositories read-only. Check the owner, branch and commit before a write.
- Favor performance, reliability, complete behavior and maintainable code. Reconsider earlier implementations when a better solution fits the request. Follow changes through the interface, persistence, installation, documentation and affected tests.
- Obtain decisions before starting unattended work. Show progress and relevant problems, allow cancellation where appropriate and keep operations independent. Preserve useful results immediately. Resume interrupted work where possible. Avoid repeating costly requests. Keep recoverable errors local to the affected item. Protect valuable data and require confirmation for consequential actions.
- Use ordinary American English throughout. Name the program, control, file or command the reader needs. Check the instructions against the actual interface. Keep internal deliberations private. Describe how to use, test and maintain the app. Write public release notes about shipped behavior.
- Keep the interface responsive. Follow one player at a time. Store listens independently of the threshold. Editing a catalog entry protects the checked fields across refreshes. The app can show a saved recording while continuing to observe the current one. Keep secrets and personal logs out of public diagnostics.
- Test the behavior affected by a change. Verify the actual installed files and any interactions that depend on the operating system. Preserve completed checks and avoid repeating unaffected work. Before a long unattended operation, save the current state, record what is pending and add the run number when available.
- The [README](README.md) contains installation and build instructions. Maintain its attribution, contents, author section and closing technical section. Keep pictures and direct download links current.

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

Run **Prepare the 0.1.0 downloads** manually at the commit to release. Use **all** to build the six downloads. Leave publication unchecked for a draft. Use a single platform to repair a failed job. For **assemble**, supply the numeric identifiers after `/actions/runs/` in the earlier run addresses, separated by spaces, newest first. To publish an existing draft, use the same revision and select **Publish the verified draft and verify immutable downloads**. The script rechecks the draft against the packages before publication. The script accepts only matching sources and packaging inputs from this repository. Check the tag target, download names and checksums before publishing. Verify the immutable release and compare downloaded files with the published SHA-256 list. Finally compare the public branch with the tested revision.
