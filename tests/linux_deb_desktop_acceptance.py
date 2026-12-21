#!/usr/bin/env python3
"""Check Biofeedback's Linux desktop integration inside a local .deb without installing it."""
import argparse
from configparser import ConfigParser, Error as ConfigError
from pathlib import Path
import subprocess
import tarfile
import tempfile


BINARY = "usr/bin/biofeedback"
DESKTOP = "usr/share/applications/biofeedback.desktop"
ICON = "usr/share/icons/hicolor/scalable/apps/biofeedback.svg"


def inspect(package, expected_arch):
    arch = subprocess.run(
        ["dpkg-deb", "--field", str(package), "Architecture"],
        check=True, capture_output=True, text=True, timeout=30,
    ).stdout.strip()
    if arch != expected_arch:
        raise ValueError(f"architecture is {arch!r}, expected {expected_arch!r}")

    with tempfile.TemporaryFile() as tar_data:
        subprocess.run(["dpkg-deb", "--fsys-tarfile", str(package)],
                       check=True, stdout=tar_data, timeout=60)
        tar_data.seek(0)
        with tarfile.open(fileobj=tar_data, mode="r:") as contents:
            members = {}
            for entry in contents:
                name = entry.name.removeprefix("./")
                if name in (BINARY, DESKTOP, ICON):
                    if name in members:
                        raise ValueError(f"duplicate package entry: /{name}")
                    members[name] = entry
            for name in (BINARY, DESKTOP, ICON):
                if name not in members or not members[name].isfile() or not members[name].size:
                    raise ValueError(f"missing or empty regular file: /{name}")

            if not (members[BINARY].mode & 0o001):
                raise ValueError(f"/{BINARY} is not executable for ordinary users")
            if members[DESKTOP].size > 64 * 1024:
                raise ValueError("unexpectedly large desktop entry")
            with contents.extractfile(members[DESKTOP]) as entry_file:
                entry_text = entry_file.read().decode("utf-8")
            # Desktop Entry groups do not inherit Python's [DEFAULT] keys.
            parser = ConfigParser(interpolation=None, default_section="")
            parser.optionxform = str
            parser.read_string(entry_text)
            entry = parser["Desktop Entry"]
            for key, value in {"Type": "Application", "Exec": "biofeedback",
                               "Icon": "biofeedback", "Terminal": "false"}.items():
                if entry.get(key) != value:
                    raise ValueError(f"desktop entry {key} must be {value!r}")
            # Match the packaged program, not whatever happens to be on the test host.
            if "TryExec" in entry and entry["TryExec"] not in ("biofeedback", "/" + BINARY):
                raise ValueError("desktop entry TryExec must name the packaged biofeedback program")
            for key in ("NoDisplay", "Hidden"):
                if entry.get(key, "false") != "false":
                    raise ValueError(f"desktop entry {key} must not hide the menu item")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path, help="already downloaded Biofeedback .deb")
    parser.add_argument("--arch", required=True, choices=("amd64", "arm64"))
    args = parser.parse_args()
    try:
        inspect(args.package.resolve(strict=True), args.arch)
    except (OSError, ValueError, KeyError, ConfigError, tarfile.TarError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Desktop package check failed: {error}\n")
    print(f"Desktop integration is present in {args.arch} package (not installed or run).")


if __name__ == "__main__":
    main()
