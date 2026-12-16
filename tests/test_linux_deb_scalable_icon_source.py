"""Offline overlap check for the Linux launcher and its scalable source icon."""
from configparser import ConfigParser
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import unittest
from xml.etree import ElementTree

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON, inspect


ROOT = Path(__file__).resolve().parents[1]
SVG = "{http://www.w3.org/2000/svg}"


@unittest.skipUnless(shutil.which("dpkg-deb"), "requires dpkg-deb")
class DebScalableIconTests(unittest.TestCase):
    def test_source_launcher_resolves_to_its_archived_scalable_svg(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            stage = root / "fixture"
            files = {
                "DEBIAN/control": (
                    b"Package: biofeedback-fixture\nVersion: 1\nArchitecture: amd64\n"
                    b"Maintainer: Fixture <fixture@example.test>\nDescription: Offline fixture\n"
                ),
                BINARY: b"Fictional placeholder, not a program.\n",
                DESKTOP: (ROOT / "packaging/linux/biofeedback.desktop").read_bytes(),
                ICON: (ROOT / "resources/biofeedback.svg").read_bytes(),
            }
            for name, value in files.items():
                destination = stage / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(value)
            (stage / BINARY).chmod(0o755)
            archive = root / "fixture.deb"
            subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                           check=True, capture_output=True, timeout=20)

            inspect(archive, "amd64")
            with tempfile.TemporaryFile() as data:
                subprocess.run(["dpkg-deb", "--fsys-tarfile", archive], check=True,
                               stdout=data, timeout=20)
                data.seek(0)
                with tarfile.open(fileobj=data, mode="r:") as entries:
                    by_name = {entry.name.removeprefix("./"): entry for entry in entries}
                    with entries.extractfile(by_name[DESKTOP]) as entry:
                        launcher = ConfigParser(interpolation=None)
                        launcher.optionxform = str
                        launcher.read_string(entry.read().decode("utf-8"))
                    key = launcher["Desktop Entry"]["Icon"]
                    self.assertEqual(str(Path(ICON).parent / (key + ".svg")), ICON)
                    with entries.extractfile(by_name[ICON]) as icon:
                        bits = icon.read()

            self.assertEqual(bits, files[ICON])
            svg = ElementTree.fromstring(bits)
            self.assertEqual(svg.tag, SVG + "svg")
            box = [float(value) for value in svg.attrib["viewBox"].split()]
            self.assertEqual(len(box), 4)
            self.assertGreater(box[2], 0)
            self.assertGreater(box[3], 0)
            self.assertTrue(any(child.tag in {SVG + "path", SVG + "rect", SVG + "circle"}
                                for child in svg))


if __name__ == "__main__":
    unittest.main()
