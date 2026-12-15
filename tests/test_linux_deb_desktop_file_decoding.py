"""Exercise malformed desktop metadata in locally built synthetic packages."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
ENTRY = b"[Desktop Entry]\nType=Application\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n"


@unittest.skipUnless(shutil.which("dpkg-deb"), "dpkg-deb is required")
class DesktopFileDecodingTests(unittest.TestCase):
    def test_bad_utf8_or_missing_section_cannot_print_a_success_message(self):
        cases = [("valid",ENTRY+"Name=Próba\n".encode(),True),
                 ("bad-utf8",ENTRY+b"Name=\xff\n",False),
                 ("bad-section",ENTRY.replace(b"[Desktop Entry]",b"[Other]"),False)]
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for name,desktop,valid in cases:
                with self.subTest(name=name):
                    stage = root / name
                    for file, data in {
                        "DEBIAN/control":b"Package: fixture-desktop\nVersion: 1\nArchitecture: amd64\nMaintainer: Fixture <f@example.invalid>\nDescription: Test fixture\n",
                        "usr/bin/biofeedback":b"synthetic placeholder\n",
                        "usr/share/applications/biofeedback.desktop":desktop,
                        "usr/share/icons/hicolor/scalable/apps/biofeedback.svg":b"synthetic icon\n",
                    }.items():
                        path=stage/file
                        path.parent.mkdir(parents=True,exist_ok=True)
                        path.write_bytes(data)
                    (stage/"usr/bin/biofeedback").chmod(0o755)
                    pkg=root/(name+".deb")
                    subprocess.run(["dpkg-deb","--build","--root-owner-group",str(stage),str(pkg)],
                                   check=True,capture_output=True,timeout=30)
                    result=subprocess.run([sys.executable,str(CHECKER),str(pkg),"--arch","amd64"],
                                          capture_output=True,text=True,timeout=30)
                    self.assertEqual(result.returncode,0 if valid else 1,result.stderr)
                    if valid:
                        self.assertIn("not installed or run",result.stdout)
                    else:
                        self.assertFalse(result.stdout)
                        self.assertIn("Desktop package check failed:",result.stderr)
