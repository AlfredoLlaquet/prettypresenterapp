"""Install the optional browser connection for the current desktop account."""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import tempfile


HOST = "prettypresenterbridge"
PREVIOUS_HOST = "org.prettyapps.presenter"
DESCRIPTION = "Pretty Presenter™ browser connection"
SOURCE = Path(__file__).resolve().parent / "extension" / "addon"
ROOT = Path.home() / ".local/share/prettypresenter"
ADDON = ROOT / "extension/addon"
LAUNCHER = ROOT / "prettypresenterbridge"
CONFIG = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config")
DIRECTORIES = {
    "firefox": Path.home() / ".mozilla/native-messaging-hosts",
    "chromium": CONFIG / "chromium/NativeMessagingHosts",
    "chrome": CONFIG / "google-chrome/NativeMessagingHosts",
}


def save(path, data, mode=0o600):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as handle:
        temporary = Path(handle.name)
        try:
            handle.write(data)
            handle.flush()
            temporary.chmod(mode)
            temporary.replace(path)
        finally:
            temporary.unlink(missing_ok=True)


def owned(path, expected=None):
    if path.is_symlink() or not path.is_file():
        return False
    try:
        manifest = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return False
    if isinstance(manifest, dict) and manifest.get("description") == "Pretty Presenter browser connection":
        manifest["description"] = DESCRIPTION
    if expected is not None:
        return manifest == expected
    return (isinstance(manifest, dict) and manifest.get("name") == path.stem
            and manifest.get("path") == str(LAUNCHER) and manifest.get("type") == "stdio"
            and manifest.get("description") == DESCRIPTION)


def remove():
    for folder in DIRECTORIES.values():
        for name in (HOST, PREVIOUS_HOST):
            manifest = folder / (name + ".json")
            if owned(manifest):
                manifest.unlink()
                print("Removed", manifest)
    LAUNCHER.unlink(missing_ok=True)
    for file in SOURCE.iterdir():
        (ADDON / file.name).unlink(missing_ok=True)
    for folder in (ADDON, ADDON.parent, ROOT):
        if folder.is_dir() and not any(folder.iterdir()):
            folder.rmdir()
    print("Remove Pretty Presenter™ for YouTube Music from each browser that uses it.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["addon", *DIRECTORIES, "remove"])
    parser.add_argument("identifier", nargs="?")
    args = parser.parse_args()
    if args.action == "remove":
        return remove()
    if args.action == "addon":
        for file in SOURCE.iterdir():
            save(ADDON / file.name, file.read_bytes())
        print("Load the extension from", ADDON)
        return
    if not (ADDON / "manifest.json").is_file():
        parser.error("Run this script with the argument 'addon' first.")
    destination = DIRECTORIES[args.action] / (HOST + ".json")
    if destination.is_symlink() or (destination.exists() and not owned(destination)):
        parser.error(f"Another browser connection uses {destination}. Check that file before registering Pretty Presenter™.")
    flatpak = shutil.which("flatpak")
    if not flatpak:
        parser.error("Run this script from a terminal on the Linux desktop where you installed Flatpak.")
    manifest = {"name": HOST, "description": DESCRIPTION,
                "path": str(LAUNCHER), "type": "stdio"}
    if args.action == "firefox":
        extension = json.loads((SOURCE / "manifest.json").read_text(encoding="utf-8"))
        manifest["allowed_extensions"] = [extension["browser_specific_settings"]["gecko"]["id"]]
    else:
        if not re.fullmatch("[a-p]{32}", args.identifier or ""):
            parser.error("Supply the 32-letter identifier shown in the browser's extension list.")
        manifest["allowed_origins"] = [f"chrome-extension://{args.identifier}/"]
    # The browser starts a host path. Both programs run inside the installed Flatpak.
    command = (f"#!/bin/sh\nexec {shlex.quote(flatpak)} run --user "
               "--command=prettypresenterbridge org.thecrumbs.PrettyPresenter\n")
    save(LAUNCHER, command.encode(), 0o700)
    save(destination, (json.dumps(manifest, indent=2) + "\n").encode())
    print("Saved the browser connection settings in", destination)
    previous = destination.with_name(PREVIOUS_HOST + ".json")
    if owned(previous, {**manifest, "name": PREVIOUS_HOST}):
        try:
            previous.unlink()
            print("Removed the old registration at", previous)
        except OSError as error:
            print("Could not remove the old registration at", previous, error)


if __name__ == "__main__":
    main()
