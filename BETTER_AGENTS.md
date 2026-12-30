In this file, the agents must maintain the change history, record the decisions made, keep an up-to-date map of all repository files explaining their purpose, explain the directives to be followed, and document how new decisions translate into new or updated directives and files. This documentation file can grow as much as convenience requires. At the same time, information about old decisions, functionalities, or actions that are no longer applicable and whose interest has become only historic may be erased.

# Maintaining Pretty Presenter™

## Version 0.4.0

Keep the trademark on the public name, including the desktop launcher, shortcuts and browser extension. Keep the existing executable names, browser identifiers, data paths and cloud folder names. Recognize older registration descriptions only after checking ownership. General settings start with the player underneath the logo. The live song belongs on the panel.

Artist totals count all listens by that artist that meet the play threshold. Preserve listening durations, historical records and the appearance of the former artist time field when loading a saved layout. Detailed banner fits the same fields as Detailed into 920 × 190 pixels. Preserve automatic spacing for time, year and genre and the independent release years. Player metadata can fill empty year and genre fields.

A selected AI provider suspends MusicBrainz even when no key is available or the daily limit is zero. Remember the MusicBrainz preference for when AI is off. Keep retry times, pending searches, key sources and AI usage local. Count paid attempts before sending them. Mark individual fields answered only on a valid reply. Limit panel messages to the missing biography for the displayed artist. Protect manual edits including an intentionally empty biography. Saving is available only for unsaved changes or after a failed save.

At startup and on exit, use a movable progress window without a close or cancel action. At startup other windows remain available. Disable quitting until the initial synchronization ends. Before quitting, finish listening, stop incoming updates and check for unsent changes and unconfirmed transfers. Wait for the worker and confirm late changes. Retry temporary failures twice, then report any unfinished transfer and preserve the local data. Respect pause and timing preferences.

### Checks for 0.4.0

Reviewed the [Google Drive API changes](https://developers.google.com/workspace/drive/release-notes), [desktop sign-in flow](https://developers.google.com/identity/protocols/oauth2/native-app) and [file permissions](https://developers.google.com/workspace/drive/api/guides/api-specific-auth). The Drive v3 file operations, desktop callback and drive.file permission still apply. Checked the [Proton Drive CLI downloads](https://proton.me/download/drive/cli/index.html), [browser login](https://developer.proton.me/drive-cli/reference/auth-login), [session storage](https://developer.proton.me/drive-cli/guides/environment-variables), [listing format](https://developer.proton.me/drive-cli/reference/filesystem-list), [download](https://developer.proton.me/drive-cli/reference/filesystem-download) and [upload](https://developer.proton.me/drive-cli/reference/filesystem-upload) commands. The published version remains 0.9.0 with FreeBSD, Linux, macOS and Windows downloads. OpenBSD still lacks a native Proton download. No provider setup changes are required from 0.3.0.

The Debian 13 QEMU desktop passed all nine application tests, the browser helper protocol, simulated browser extension, startup and offline guide checks. The panel test rendered all five layouts. Its Detailed and Detailed banner captures illustrate the guide. The cloud tests used simulated services, including a transfer lasting more than five seconds and a late change. The encyclopedia tests used recorded replies, including a busy response with a requested delay across a restart. No live cloud or paid AI accounts were used.

[Run 27](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/52650724897) started from `4b1c7e534e4af6458cbb6e85e30e9381a655035e` with all platforms, macOS 15 for the Apple silicon installation and publication enabled after verification. The Debian tests also passed when quitting during a running transfer and retrying an interrupted upload. Help and startup passed at 100 and 160 percent scaling.

OpenBSD compiled the application but the package builder rejected the trademark symbol in the port description. Keep that description in plain ASCII and retain the full name in the desktop launcher. Rebuild only OpenBSD, then combine the verified installers with the successful results from run 27. Verify publication and all downloads, record measured sizes in the README and advance the public branch by fast-forward.

## Version 0.3.0

The panel and tray menus open About Pretty Presenter™ and Licenses. The reader includes the project license, product notices, badge and library notices offline. General in Settings sizes its rows to the content and lets the page scroll while keeping the window buttons accessible. Truncated panel labels show their complete text on hover.

Pretty Presenter uses its own data folder and settings file. Leave the Qt organization and domain empty. Read the old application’s settings only during the one-time move, with inheritance disabled. Hold both locks, check the database copy and settings before cleanup, and never replace a differing file or remove another program’s data. Keep Google’s local sign-in and the tools folder in place. Give Proton commands a private cache and keep using the existing credential store. Only the three environment variables prefixed with `PRETTYPRESENTER_` supply AI keys. The browser registers `prettypresenterbridge` and removes the matching previous registration only after the new registration succeeds.

Use the current song’s playback bar in YouTube Music. The media element can cover multiple songs. If the bar is in transition, leave times unknown and accept a later duration for matching. Recording and album release years substitute for each other in the interface and history searches. Keep the two original facts independent. History builds an index of album years in a temporary table. There is no change to the stored schema or the play threshold. The app no longer calculates or displays the artist rank.

In Detailed, measure the widest clock reading for the track and font. Reserve four digits for the year, give the remaining width to the genre and omit gaps for missing fields. Keep unchanged active defaults by name. Recognize the original 0.2.0 layouts by comparing all fields, including the previous loader’s rounding. Keep full definitions for custom and named layouts. Skip unknown fields on loading. Never rewrite a saved layout just to remove an obsolete field.

### Checks for 0.3.0

The [Google Drive changes](https://developers.google.com/workspace/drive/release-notes), [desktop sign-in](https://developers.google.com/identity/protocols/oauth2/native-app), [Drive permissions](https://developers.google.com/workspace/drive/api/guides/api-specific-auth), [Proton downloads](https://proton.me/download/drive/cli/index.html), [command documentation](https://developer.proton.me/drive-cli/reference/filesystem-upload) and [session settings](https://developer.proton.me/drive-cli/guides/environment-variables) were reviewed against 0.2.0. Google Drive v3 and Proton Drive CLI 0.9.0 still support the transfers. Existing connections require no new setup for this upgrade.

The Debian 13 QEMU desktop passed all nine application tests, the browser helper round trip, extension simulations, offline Help and startup checks at normal and 160 percent scaling. The five Settings tabs, About, Licenses and the updated Detailed illustration were inspected. A separate profile created by version 0.2.0 recorded a simulated song and exited. Version 0.3.0 moved its music, settings and cache, recognized the original wide banner, and removed the obsolete folders. Both databases passed SQLite integrity checks. Their persistent schema and listening records matched. The provider tests use simulated accounts. The extension tests simulate the playback bar.

[Run 23](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51799223706) built and installed the Flatpak. Both FreeBSD builds reproduced a narrow-panel failure. Qt’s fallback font on a system without installed fonts left 31 pixels for the genre before a 42-pixel resize. The first implementation cut into the year once the genre ran out of space. The cover and controls now shrink when the measured clock and year require more room. The panel test passed on Debian both with desktop fonts and with an empty font directory. The Windows panel test also stopped the release. Test diagnostics now go to the console on Windows.

Further Debian upgrade checks preserved a custom accent and another application’s files, ignored an organization-wide setting, and recovered a committed change from a SQLite write-ahead log after a simulated interruption. Firefox, Chromium and Chrome registrations produced by the 0.2.0 helper were upgraded using the installed path and original identifiers.

Run 23 stopped before publication. [Run 24](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51800266462) built the six installers from `895f5d9057378f43b1aa7951a1292bea86fd905c`. All nine application tests passed on Windows and the Intel Mac. FreeBSD 14.4, FreeBSD 15.1 and OpenBSD 8.0 each passed eight tests, then exercised the player through the installed browser helper on clean systems. Both FreeBSD packages passed with the Quarterly and Latest catalogs. Windows, OpenBSD and the Linux Flatpak passed their installation checks. The native and Flatpak registration tests covered replacing the previous browser identifier.

On Debian, the revised panel, the browser round trip, both scaling checks and the qmake build passed. Upgrading an unmodified Detailed layout followed the new default. Selecting View License from About after filtering the notices opened the complete GPL. Pausing, resuming, reporting a second song and supplying its duration late produced one listen per song with the correct lengths after restart. A second launch recovered a hidden panel. Entering only an album year made both tracks searchable by that year and filled the panel and details while leaving the stored recording years empty.

[Run 25](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51801536663) verified that the application and installer sources matched run 24, checked the disk image, installed the universal app on macOS 15 with Apple silicon, ejected the image and launched and removed the installed copy. Both the app and browser helper contained the Intel and Apple silicon architectures. The duplicate Apple silicon check in run 24 was canceled while still waiting for a machine. [Run 26](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51801698517) assembled the verified packages from runs 25 and 24 and published the [immutable release](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/tag/v0.3.0) at `af50bee9235c338ddc697bbadeeeab4714e11207`. GitHub verified the signed build record, release attestation, tag and all nine uploaded files. The job downloaded each file again, compared it byte for byte with the original and checked all seven entries in SHA256SUMS. An independent Debian build of the source archive matched its published SHA-256 digest. The README on the public branch lists the six measured installer sizes.

## Version 0.2.0

**Cloud Storage** can keep the music database synchronized through Google Drive or Proton Drive. The default is local storage. All five systems support Google Drive. The Proton option requires Proton Drive CLI and is unavailable on OpenBSD. Keep this implementation in Pretty Presenter. It has no build dependency on another application. Each computer keeps its own layout, other preferences, connection files, usage counters and cached pictures.

The app keeps the live database on local storage. An interruption can leave changes waiting for the next transfer. The app associates each listen with one permanent identifier, including when it upgrades an older database. Independent copies of a history made before the upgrade get different identifiers. Keep the warning and recovery instructions in the README and offline Help. Merge corrections by field, preserve both conflicting choices until someone resolves them and distinguish a deliberately blank field from a request to resume automatic lookups.

Preserve the checks on the account, folder, generation, file revisions, checksums and transfer schema. Use the same Google desktop client on each participating computer and keep the permission limited to `drive.file`. Never transfer the live database, a journal, an API key, a sign-in or a local setting. Keep destructive decisions explicit and back up the affected music first. Retire only revisions included in a verified complete copy. Keep automatic retries independent of the interface. An expired sign-in requires an explicit connection.

### Release checks for 0.2.0

The Debian 13 QEMU desktop passed the application startup and offline guide checks, listening history and encyclopedia regressions, simulated provider transfers, database merging, conflict resolution through Settings, cancellation and synchronization across simulated computers. Checks included a lost reply, a corrupt transfer, separate listens at the same instant, both replacement choices and concurrent edits. The desktop also displayed the local default in Cloud Storage and the instructions for a missing Google client file. No personal cloud account was used.

Two isolated desktop profiles also exchanged individual listening records using the running application and a simulated Proton program. The second profile sent a new listen on exit. The first received it on restart. Both the complete copy and the update passed the SQLite integrity check and contained only the transfer header, recordings, listens and encyclopedia.

[Run 18](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51632159981) passed the Linux installation test. On both FreeBSD versions and OpenBSD the simulated drive could invoke a one-time callback twice. The test now explicitly clears the callback before invocation. Windows could not open a downloaded change with a long path. Incoming transfers now use a single digest of the destination and file name. The revised synchronization test and startup check passed on Debian. The previous Mac job was still waiting for a machine when the obsolete run was canceled. Nothing was published.

[Run 19](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51633138533) built the six installers from `3f19a6560208ed929b7d775645855761c9795068`. All eight application tests passed on Windows and the Intel Mac. The BSD builds passed seven tests each and ran the player test with the installed browser helper on clean machines. Both FreeBSD packages passed with the Quarterly and Latest catalogs. OpenBSD 8.0, Windows and the Linux Flatpak passed their installation checks. The Intel Mac installed, launched and removed the universal app. GitHub could not assign the first Apple silicon job to a machine. The release step stopped before signing or publication.

[Run 21](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51636617446) verified the same disk image, installed the app on Apple silicon with macOS 26, opened it after ejecting the image and removed it. The unassigned retry in run 19 and the unassigned macOS 15 check in [run 20](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51635720236) were canceled after the installation succeeded.

[Run 22](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51637759557) assembled the verified packages from runs 21 and 19 and published the [immutable release](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/tag/v0.2.0) at `cb579326fb6d476a8846034f8e580ba524723054`. GitHub verified the signed build record, release attestation, tag and each published asset. The release job downloaded all nine files and compared them byte for byte with the originals. The six installers and source archive also matched the seven published checksums. The README lists all the direct links and the measured download sizes.

## Version 0.1.1

Pretty Presenter includes a floating panel, connections to desktop players, an optional YouTube Music extension, local listening history and a music encyclopedia. The desktop application, helper, browser registration, data locations, shortcuts and release packages use the Pretty Presenter name. The README supplies the complete illustrated guide both on GitHub and in **Pretty Presenter Help**. The Linux Flatpak uses shared application sockets for the browser connection and for recovering a hidden window.

The release provides FreeBSD 14 and 15 packages, a package built from an OpenBSD 8.0 port, a Linux Flatpak, one universal Mac disk image and a per-account Windows installer.

### Release checks

[Run 11](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51589661305) built all six installers. Clean installation, launch and removal passed on OpenBSD 8.0, FreeBSD 14.4 and 15.1 with both the Quarterly and Latest catalogs, Windows x64 and an Intel Mac.

[Run 12](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51590497574) verified the installed Flatpak after the test separated two clicks on the same button. The app saved a listen, displayed a local cover, accepted a second launch and exchanged commands with a simulated player and browser. A simulated KWin service checked the panel requests.

[Run 15](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51598357001) installed the same disk image on Apple silicon, checked both architectures in the application and helper, opened the installed copy after ejecting the image and removed it. The revised test uses `lipo -archs`. The unassigned checks in [Run 13](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51595185700), [Run 14](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51597959925) and [Run 16](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51601479012) contributed no packages.

[Run 17](https://github.com/AlfredoLlaquet/prettypresenterapp/actions/runs/51603735398) published the [immutable release](https://github.com/AlfredoLlaquet/prettypresenterapp/releases/tag/v0.1.1) at `2d0b8eb3aab3b208e6e6f85a1a92dd5840562bb5`. GitHub verified the signed build record, release tag and release attestation. The job downloaded all nine published files, compared each with its original and checked the seven entries in `SHA256SUMS`. Independent copies of the source archive and checksum list matched the published digests. The README on the public branch adds the measured package sizes to the installation table.

## Application behavior

Qt 6 supplies the same panel and settings on all five systems. Keep desktop-specific playback code in the player connection. A tray menu and a second launch both provide access to the panel. This gives people a way back when their desktop has no tray or the panel ignores mouse clicks.

On Plasma, ask KWin to change only the panel belonging to the current process. On native systems the script checks the process number. In the Flatpak it checks the desktop identifier. In both cases it checks the title and uses the selected stacking preference. Keep song text and other external input out of the script. Unload the script after the request and leave KDE’s saved rules alone. Other desktops use Qt’s ordinary window options.

One local SQLite database keeps the listening history independent of network availability. The app logs every observed listen and calculates the play count using the current threshold. Changes to that threshold preserve the original listening times. The music encyclopedia grows on demand. A saved biography belongs to the artist, so a second recording by that artist can display it immediately.

MusicBrainz and AI lookups start disabled. AI requests have a daily limit of ten by default. Keep API keys out of the database. Manual changes take precedence over provider replies. Test requests with simulated services so a build requires no account or paid API calls.

## Decisions and working rules

- Before each release, compare the official Google Drive and OAuth changes and the Proton Drive CLI releases, commands, output, authentication, session storage and platform support with the previous release. Update the connections and tests as needed. Record the sources, versions and result here. In the README’s Update section explain exactly what someone upgrading must do for each provider, including when no action is necessary.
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
| `CMakeLists.txt`, `prettypresenter.pro` | Build and test targets for CMake and an alternate qmake build on BSD and Linux. |
| `assets/presenter.png`, `assets/presenter.ico`, `assets/resources.qrc`, `assets/guide.qrc` | DJ portrait, Windows icon and embedded Qt resources including the README and its illustrations. |
| `assets/bsd-first.svg` | [BSD first](https://github.com/AlfredoLlaquet/bsd-first) badge, CC0. |
| `assets/bsd-first-light.png`, `assets/bsd-first-dark.png`, `assets/CC0-1.0`, `assets/LGPL-3`, `assets/Product-Notices.txt` | Light and dark renditions of the badge and offline notices for the badge, libraries and product. |
| `src/about.cpp`, `src/about.h` | About dialog and searchable offline license reader. |
| `src/storage.cpp`, `src/storage.h`, `tests/storage_test.cpp` | Application data path, isolated settings, verified move from 0.2.0 and tests for interruption, conflicting files and unrelated data. |
| `src/main.cpp`, `src/model.h`, `src/guide.h` | Startup, single instance, settings, artwork, application menus, the illustrated Help window and the shared recording, facts and statistics types. |
| `src/panel.h`, `src/panel.cpp`, `src/appearance.h`, `src/appearance.cpp` | Render the panel, handle input and save the editable layouts. |
| `src/plasma.h` | Ask KDE Plasma 6 to apply the panel’s taskbar and stacking choices after the first frame. |
| `src/players.h`, `src/players.cpp` | Listen for player reports and route controls to the selected source. |
| `src/history.h`, `src/history.cpp` | Time and save listens, compute totals and search the history. |
| `src/encyclopedia.h`, `src/encyclopedia.cpp` | Look up and edit music information, manage request limits and store facts. |
| `src/cloudcontroller.h`, `src/cloudcontroller.cpp` | Connect the Cloud Storage settings to the background worker, schedule transfers, show progress and review competing edits. |
| `src/cloudprovider.h`, `src/cloudprovider.cpp` | Verify the account and folder, find the Proton Drive program and transfer files through the selected service. |
| `src/cloudlogin.cpp`, `src/cloudgoogle.cpp` | Sign in to Google in a browser, renew the local session and send file requests to Google Drive. |
| `src/cloudsync.h`, `src/cloudsync.cpp` | Back up and combine music, track verified transfers, resume after interruptions and consolidate older changes. |
| `src/musicreplica.h`, `src/musicreplica.cpp` | Track local changes in SQLite, validate incoming music, combine listening records and reconcile encyclopedia corrections. |
| `docs/banner.png`, `docs/details.png`, `docs/detailed-banner.png`, `docs/square.png` | Panel test captures using a fictional recording. |
| `extension/CMakeLists.txt`, `extension/prettypresenterbridge.pro`, `extension/channel.h`, `extension/host.cpp` | Build and register the browser helper and connect to the desktop process. |
| `extension/addon/manifest.json`, `extension/addon/song.js`, `extension/addon/connection.js`, `extension/test.mjs` | Declare browser permissions, read the current YouTube Music song, relay messages and test the extension. |
| `tests/players_test.cpp`, `tests/history_test.cpp`, `tests/encyclopedia_test.cpp`, `tests/panel_test.cpp` | Simulate playback changes, exercise a temporary database and history window, simulate provider replies and render the panel. |
| `tests/cloudcontroller_test.cpp`, `tests/cloudprovider_test.cpp` | Exercise the settings and scheduling with a simulated worker, Google replies and a simulated Proton helper on supported Unix systems. |
| `tests/cloudsync_test.cpp`, `tests/musicreplica_test.cpp` | Exercise interruption, restart, backup and replacement across computers, database migration, protected edits, conflicts and rollback. |
| `packaging/Info.plist.in`, `packaging/presenter.rc`, `packaging/prettypresenter.desktop` | Mac application metadata, Windows icon binding and Unix launcher. |
| `packaging/unix-release.sh`, `packaging/freebsd/package.py` | Build and test the BSD downloads. Assemble native FreeBSD packages with the installed dependencies. |
| `packaging/openbsd/source.sh`, `packaging/openbsd/port/Makefile`, `packaging/openbsd/port/pkg/DESCR`, `packaging/openbsd/port/pkg/PLIST` | Produce the source archive, calculate its checksum and build the OpenBSD port with its description and file list. |
| `packaging/flatpak/build.sh`, `packaging/flatpak/org.thecrumbs.PrettyPresenter.json`, `packaging/flatpak/org.thecrumbs.PrettyPresenter.metainfo.xml.in` | Build the Linux bundle with its desktop information and permissions. |
| `packaging/flatpak/browser.py`, `packaging/flatpak/test-install.sh`, `packaging/flatpak/test-session.py` | Register the browser helper and test the installed sandbox with a simulated player, browser and window manager. |
| `packaging/mac.sh`, `packaging/macos/test-install.sh` | Build the universal image and test the installed Mac application on both processor families. |
| `packaging/windows.ps1`, `packaging/windows/setup.iss`, `packaging/windows/test-install.ps1` | Deploy Qt, compile the Inno Setup installer and check installation, launch and removal. |
| `.github/workflows/release.yml`, `packaging/assemble.sh`, `packaging/publish.sh` | Run the selected builds and installation checks, assemble and sign the release files, then check the draft and the published downloads. |

## Verification and release

Use the build and test commands in the README. Set `PRESENTER_SCREENSHOTS` to an existing folder and run `panel_test` to update the illustrations. With the same variable set, `prettypresenter --smoke-test` captures the five Settings tabs at minimum size, About and Licenses. Run `node extension/test.mjs` after changing the extension. Test browser registration and a round trip through the installed helper. On graphical desktops check player selection, pausing, a song change, the history after a restart and a second launch with the panel hidden. Simulated responses cannot establish access to a provider account or verify a live music service.

Run **Prepare the 0.4.0 downloads** manually on the working branch. Select **all** for a new build or the affected system for an individual check. The **freebsd** option covers both releases. **freebsd-14** and **freebsd-15** each select one. The Mac build runs on Intel. The second Mac checks the same disk image on Apple silicon. If GitHub cancels that job before assigning a machine, retry just the canceled job. If only that check is missing, choose **macos-arm64** and supply the numeric ID from the URL of the run that produced the Intel-tested disk image. The job checks the source revision before reusing that image. Choose a different Apple silicon machine if GitHub reports a shortage.

To reuse successful installation checks, choose **assemble** and enter the earlier IDs from the run URLs, newest first, separated by spaces. The assembler checks the repository, workflow, branch, ancestry, build inputs for each target, artifact names and archive checksums. The source archive also supplies the OpenBSD port. Generate it with `sh packaging/openbsd/source.sh port-source` on a Linux release host.

Leave publication unchecked to prepare a draft. To publish, use the same source revision with the publication option selected. Check the draft target and all downloads before publication. After publication check the signed record, immutable status, release tag and freshly downloaded files. Record results here. Changes to this maintenance record do not change the packages.
