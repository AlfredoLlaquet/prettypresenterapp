"""Create the native FreeBSD package from CMake's staged installation."""

import json
import shutil
from pathlib import Path
import subprocess
import sys


def output(*args):
    return subprocess.check_output(args, text=True).strip()


work, destination = map(Path, sys.argv[1:])
stage = work / "stage"
files = stage / "usr/local"
metadata = work / "metadata"
metadata.mkdir()
version = "0.2.0"
abi = output("pkg", "config", "ABI")
major = abi.split(":")[1]
if abi != f"FreeBSD:{major}:amd64" or major not in ("14", "15"):
    sys.exit(f"This build needs FreeBSD 14 or 15 on amd64. The running system reports {abi}.")

dependencies = {}
for package in ("qt6-base", "qt6-base_sqldriver-sqlite", "qt6-wayland", "dbus"):
    origin, installed = output("pkg", "query", "%o %v", package).split()
    dependencies[package] = {"origin": origin, "version": installed}

manifest = {
    "name": "prettypresenter", "version": version,
    "origin": "audio/prettypresenter", "categories": ["audio"],
    "comment": "Floating music panel and searchable listening history",
    "desc": "Follow a music player, control playback and keep a local music encyclopedia.",
    "www": "https://github.com/AlfredoLlaquet/prettypresenterapp",
    "maintainer": "AlfredoLlaquet@users.noreply.github.com",
    "prefix": "/usr/local", "deps": dependencies, "abi": abi,
    "licenses": ["GPL-3.0-only", "CC0-1.0"], "licenselogic": "and",
    "annotations": {"FreeBSD_version": output("uname", "-U")},
}
(metadata / "+MANIFEST").write_text(json.dumps(manifest), encoding="utf-8")
plist = work / "plist"
entries = sorted(str(path.relative_to(files)) for path in files.rglob("*") if path.is_file())
plist.write_text("@owner root\n@group wheel\n" + "\n".join(entries) + "\n", encoding="utf-8")
subprocess.run(["pkg", "create", "-m", metadata, "-p", plist, "-r", stage, "-o", work], check=True)
shutil.copyfile(work / f"prettypresenter-{version}.pkg",
    destination / f"prettypresenter-{version}-FreeBSD-{major}-amd64.pkg"
)
