"""Test the installed panel from the host, with simulated players and KWin."""
import json
from pathlib import Path
import select
import sqlite3
import struct
import subprocess
import time

import dbus
import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
from PIL import Image
from Xlib import X, display


APP = "org.thecrumbs.PrettyPresenter"
PLAYER = "org.mpris.MediaPlayer2.Player"
COVER = Path.home() / ".cache/media-art/presenter-test.png"
DATABASE = Path.home() / ".var/app" / APP / "data/prettypresenter/music.sqlite"


class Player(dbus.service.Object):
    received = False

    @dbus.service.method("org.freedesktop.DBus.Properties", in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        assert interface == PLAYER
        metadata = dbus.Dictionary({
            "xesam:title": "An evening in Barcelona",
            "xesam:artist": dbus.Array(["The Live Test Band"], signature="s"),
            "mpris:artUrl": COVER.as_uri(),
            "mpris:length": dbus.Int64(240000000),
            "mpris:trackid": dbus.ObjectPath("/recording"),
        }, signature="sv")
        return {"PlaybackStatus": "Playing", "Metadata": metadata, "Position": dbus.Int64(10000000)}

    @dbus.service.method(PLAYER, in_signature="", out_signature="")
    def Next(self):
        self.received = True


class Scripting(dbus.service.Object):
    script = None
    unloaded = False

    @dbus.service.method("org.kde.kwin.Scripting", in_signature="ss", out_signature="i")
    def loadScript(self, path, name):
        assert name == path
        self.script = Path(path)
        source = self.script.read_text()
        assert APP in source and 'w.caption === "Pretty Presenter™"' in source
        assert "w.skipTaskbar = true" in source and "w.keepAbove =" in source
        return 81

    @dbus.service.method("org.kde.kwin.Scripting", in_signature="s", out_signature="b")
    def unloadScript(self, name):
        self.unloaded = self.script == Path(name)
        return self.unloaded


class Script(dbus.service.Object):
    requested = False

    @dbus.service.method("org.kde.kwin.Script", in_signature="", out_signature="")
    def run(self):
        self.requested = True


def wait_for(check, description):
    context = GLib.MainContext.default()
    deadline = time.monotonic() + 16
    while time.monotonic() < deadline:
        while context.pending():
            context.iteration(False)
        if panel.poll() is not None:
            raise RuntimeError(f"The panel closed while waiting for {description}")
        if check():
            print("Verified", description)
            return
        time.sleep(0.06)
    raise RuntimeError(f"Timed out while waiting for {description}")


def recorded(title):
    if not DATABASE.exists():
        return False
    try:
        with sqlite3.connect(DATABASE.as_uri() + "?mode=ro", uri=True) as db:
            return db.execute("SELECT id FROM history_recording WHERE title=?", (title,)).fetchone()
    except sqlite3.OperationalError:
        return False


def click_next():
    subprocess.run(["xdotool", "mousemove", "--window", window_id, "265", "148",
                    "click", "1"], check=True)


DBusGMainLoop(set_as_default=True)
bus = dbus.SessionBus()
player_name = dbus.service.BusName("org.mpris.MediaPlayer2.TestBand", bus)
player = Player(player_name, "/org/mpris/MediaPlayer2")
kwin_name = dbus.service.BusName("org.kde.KWin", bus)
scripting = Scripting(kwin_name, "/Scripting")
script = Script(kwin_name, "/Scripting/Script81")
COVER.parent.mkdir(parents=True, exist_ok=True)
Image.new("RGB", (72, 72), (19, 229, 47)).save(COVER)
command = ["flatpak", "run", "--env=QT_QPA_PLATFORM=xcb", "--env=QT_SCALE_FACTOR=1",
           "--env=XDG_CURRENT_DESKTOP=KDE", "--env=KDE_FULL_SESSION=true", APP]
panel = subprocess.Popen(command)
try:
    wait_for(lambda: recorded("An evening in Barcelona"), "the host player's song in the history")
    wait_for(lambda: script.requested and scripting.unloaded and not scripting.script.exists(),
             "a host-readable script and the load, run and unload requests to simulated KWin")
    result = subprocess.check_output(["xdotool", "search", "--onlyvisible", "--name", "^Pretty Presenter"],
                                     text=True)
    window_id = result.splitlines()[0]
    screen = display.Display()
    window = screen.create_resource_object("window", int(window_id))

    def shows_cover():
        # A true-color X11 visual stores the green channel in the middle byte.
        pixel = window.get_image(80, 80, 1, 1, X.ZPixmap, 0xFFFFFFFF).data
        return pixel[1] > 210 and max(pixel[0], pixel[2]) < 65

    wait_for(shows_cover, "the local cover rendered on the installed panel")
    click_next()
    wait_for(lambda: player.received, "the Next command on the host's session bus")
    subprocess.run(command, timeout=12, check=True)
    print("A second launch reached the running instance.")
    manifest = Path.home() / ".mozilla/native-messaging-hosts/prettypresenterbridge.json"
    host = json.loads(manifest.read_text())
    assert host["name"] == "prettypresenterbridge"
    assert host["allowed_extensions"] == ["presenter@thecrumbs.org"]
    helper = subprocess.Popen([host["path"]], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    payload = json.dumps({"title": "The browser connection", "artist": "Test Band", "playing": True,
                          "durationMs": 180000, "positionMs": 4000}).encode()
    try:
        helper.stdin.write(struct.pack("=I", len(payload)) + payload)
        helper.stdin.flush()
        wait_for(lambda: recorded("The browser connection"), "a song sent by the registered helper")
        # These are two separate commands to two different players. A double
        # click on the panel opens Song details instead of sending Next twice.
        time.sleep(1)
        click_next()
        assert select.select([helper.stdout], [], [], 8)[0], "The browser received no command"
        size, = struct.unpack("=I", helper.stdout.read(4))
        assert 0 < size < 65536
        assert json.loads(helper.stdout.read(size)) == {"action": "Next"}
        print("The registered helper passed Next back to the simulated browser.")
    finally:
        helper.stdin.close()
        helper.wait(timeout=10)
        assert helper.returncode == 0
finally:
    subprocess.run(["flatpak", "kill", APP], check=False)
    panel.wait(timeout=12)
    COVER.unlink(missing_ok=True)
