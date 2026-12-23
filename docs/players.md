# Following a music player

Start a song in your usual player. Pretty Music Presenter™ reads the title, artist and other details the player makes available. If you pause the song, the panel keeps its title. If you stop the player, the panel drops that song. Some players leave the song paused when you close their window.

## Choose a player

The app follows one source at a time. In automatic mode, a playing source takes precedence over a paused one. If both are playing, the YouTube Music extension takes precedence. Among otherwise equal sources, the app stays with the current one. The panel controls and listening history follow the same selection.

Choose a particular player to keep another program from taking over the panel. If the selected player is closed, the app waits for it. To follow only the YouTube Music extension, choose **YouTube Music**. To follow a browser without the extension, choose the browser itself.

A browser can report a video or podcast as a song. The app cannot always tell the difference. It receives information from the player without recording or identifying sound. Missing artwork, times or artist names usually mean the source omitted those details. Previous, play or pause, and next are requests to that player. For example, an Internet radio station may ignore a request to skip a song.

## OpenBSD, FreeBSD and Linux

The player must support [MPRIS](https://specifications.freedesktop.org/mpris/latest/Player_Interface.html), the interface that lets desktop programs share playback details and controls. Run both programs in the same desktop session. If the player has a setting for MPRIS or desktop media controls, enable it.

If the panel stays empty, open a terminal on that desktop. If you have the optional `playerctl` utility, run `playerctl --list-all`. Then run `playerctl --all-players metadata` to see which titles the players are publishing. An empty list means the desktop session has no player visible to that utility. Starting a new, separate D-Bus session for just one of the two programs would leave them unable to see each other.

## Windows

The app reads [Windows media sessions](https://learn.microsoft.com/en-us/uwp/api/windows.media.control.globalsystemmediatransportcontrolssessionmanager). A player must publish a session to appear in the list. Windows sometimes identifies an app by its package name. When a song changes, missing or delayed timing information can leave the progress bar behind the player.

## macOS

The app follows **Music** and **Spotify** through macOS automation. Start the player and play a track. Allow control of the player if macOS asks. To change that choice, open **System Settings → Privacy & Security → Automation**. The app reads available details from each running player. Spotify can provide an artwork address. The Music connection supplies text and timing information.

## Optional extension for YouTube Music

Install the extension only if you want to follow YouTube Music directly in Firefox, Chromium or Chrome. The extension requires a small program called `prettymusicbridge`. The browser starts a copy of that program for each YouTube Music tab. It carries the song details and playback commands between the tab and the desktop app. These instructions use the source tree from the same version as the app.

The extension reads the current title, artists, album, video identifier, artwork address, playback position, duration and pause state on `music.youtube.com`. It skips private tabs and suppresses updates for ads marked by the site's video player. The browser's own media session is independent and can still supply information in automatic mode. The extension sends its details to the local app. The app's history, artwork and optional online lookup settings apply there.

### Build the helper

After configuring the app with CMake, open a terminal in the source folder. On Windows with Visual Studio, use a Developer PowerShell window and run `MSBuild build\extension\prettymusicbridge.vcxproj /p:Configuration=Release /p:Platform=x64`. On other systems, use the CMake command below. If your build folder is called `build`, run the following command. Substitute your own build folder if you chose a different name.

```sh
cmake --build build --config Release --target prettymusicbridge
```

Look in `build/extension`, or in `build/extension/Release` for a build with several configurations. On Windows the filename ends in `.exe`. You can also build just the helper with Qt 6 and qmake. From the source folder on BSD, use the Qt 6 qmake command installed on your system in place of `qmake6` if necessary.

```sh
mkdir bridge-build
cd bridge-build
qmake6 ../extension/prettymusicbridge.pro
make
```

Keep the helper somewhere permanent. The browser will use the full path of the copy you register. The helper needs the Qt 6 Core and Network libraries available when the browser starts it. On Windows you can put the helper beside the desktop executable and its Qt libraries.

### Firefox

1. Open a terminal in the folder containing the helper. Run `./prettymusicbridge --register firefox`. In Windows PowerShell, run `.\prettymusicbridge.exe --register firefox`.
2. Open `about:debugging#/runtime/this-firefox` in Firefox. Choose **Load Temporary Add-on** and select `extension/addon/manifest.json` in the source folder.
3. Reload your YouTube Music tab and play a song. Select **YouTube Music** in the desktop app. The title should appear and the panel controls should act on the tab.
4. Firefox removes a temporary extension when the browser exits. To use it again, repeat steps 2 and 3. The helper stays registered.

### Chromium and Chrome

1. Open `chrome://extensions` in the browser. Enable **Developer mode**, choose **Load unpacked** and select the `extension/addon` folder. Copy the 32-letter identifier the browser shows for the extension.
2. Open a terminal in the folder containing the helper. In the following command, replace `EXTENSION_ID` with that identifier. For Google Chrome, replace `chromium` with `chrome`. On Windows use `.\prettymusicbridge.exe` in place of `./prettymusicbridge`.

   ```sh
   ./prettymusicbridge --register chromium EXTENSION_ID
   ```

3. Reload the YouTube Music tab. Play a song and select **YouTube Music** in the desktop app. If you move the extension folder, check the identifier again and repeat the registration if it changed.

### Connection problems and removal

The registration command prints the path of a small settings file named `org.prettyapps.music.json`. On Windows it also prints the registry key that points to that file. Keep those paths. If you move the helper, run the registration command again from its new folder. If the browser cannot start it, check the browser's extension errors and make sure both programs run under the same desktop account. A browser running inside a sandbox may be unable to launch a helper outside it.

To disconnect, remove the extension in the browser and close its YouTube Music tabs. To remove the registration too, delete only the settings file printed for that browser and, on Windows, its corresponding `org.prettyapps.music` registry key. The helper can then be removed when no other browser uses it.

## Testing the connections

With Node.js 18 or newer, run `node extension/test.mjs` from the source folder. This checks the extension against a simulated player bar and browser connection. Changes to the live website can affect the extension, so check an actual tab after installation.

The `players_test` executable checks the local connection. On BSD and Linux it also starts a second process that publishes two songs through MPRIS. Run the test in an isolated D-Bus session. For an additional round trip through the browser helper, run the following command from a CMake build folder that contains both programs.

```sh
dbus-run-session -- ./players_test --bridge "$PWD/extension/prettymusicbridge"
```

On macOS and Windows, omit `dbus-run-session --` and use the paths to the two executables. With either native player open, check the title, artist, pause state, song changes and controls against the player itself. The simulated connection cannot verify those programs.
