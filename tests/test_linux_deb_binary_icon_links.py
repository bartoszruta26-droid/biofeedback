"""A real synthetic .deb must supply regular binary and icon members, not links."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON, inspect


@unittest.skipUnless(shutil.which("dpkg-deb"), "requires dpkg-deb")
class DesktopPayloadLinkTests(unittest.TestCase):
    def test_links_to_valid_internal_members_are_not_payload_members(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for index, suspect in enumerate((None, BINARY, ICON)):
                with self.subTest(suspect=suspect):
                    stage = root / f"stage-{index}"
                    stage.mkdir()
                    for name, data in {
                        "DEBIAN/control": b"Package: desktop-fixture\nVersion: 1\nArchitecture: amd64\n"
                                          b"Maintainer: Fixture <fixture@example.invalid>\nDescription: Test\n",
                        BINARY: b"Fictional bytes; not executable code\n",
                        DESKTOP: b"[Desktop Entry]\nType=Application\nExec=biofeedback\n"
                                 b"Icon=biofeedback\nTerminal=false\n",
                        ICON: b"<svg xmlns=\"http://www.w3.org/2000/svg\"/>\n",
                    }.items():
                        path = stage / name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        path.write_bytes(data)
                    (stage / BINARY).chmod(0o755)
                    if suspect is not None:
                        entry = stage / suspect
                        target = entry.with_suffix(".fixture")
                        entry.rename(target)
                        os.symlink(target.name, entry)
                    pkg = root / f"fixture-{index}.deb"
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, pkg],
                                   check=True, capture_output=True, timeout=20)
                    if suspect is None:
                        inspect(pkg, "amd64")
                    else:
                        with self.assertRaisesRegex(ValueError, f"missing or empty regular file: /{suspect}"):
                            inspect(pkg, "amd64")


if __name__ == "__main__":
    unittest.main()
