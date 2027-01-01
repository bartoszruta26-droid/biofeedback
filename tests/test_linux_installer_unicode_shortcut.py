"""Check a local menu shortcut's UTF-8 path without using a real home."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SCRIPTS = Path(__file__).resolve().parents[1] / "packaging/linux"


class InstallerUnicodeShortcut(unittest.TestCase):
    def test_shortcut_retains_literal_polish_path_in_both_locales(self):
        for locale in ("C", "C.UTF-8"):
            with self.subTest(locale=locale), tempfile.TemporaryDirectory() as work:
                root = Path(work).resolve()
                home = root / "Próba źródła"
                destination = home / ".local/opt/biofeedback/Żółta próba"
                bundle, tools = root / "bundle", root / "stubs"
                for folder in (home, bundle, tools):
                    folder.mkdir()
                for name in ("install.sh", "biofeedback.desktop.in"):
                    shutil.copyfile(SCRIPTS / name, bundle / name)
                for name in ("biofeedback","run.sh","uninstall.sh"):
                    (bundle / name).write_text("#!/bin/sh\nexit 27\n", encoding="utf-8")
                id_stub = tools / "id"
                id_stub.write_text("#!/bin/sh\nprintf '%s\\n' dialout\n", encoding="utf-8")
                id_stub.chmod(0o700)
                result = subprocess.run(
                    ["/bin/bash", str(bundle / "install.sh")], cwd=root,
                    env={"HOME":str(home), "USER":"fixture", "LC_ALL":locale,
                         "PATH":f"{tools}:/usr/bin:/bin",
                         "BIOFEEDBACK_INSTALL_DIR":str(destination)},
                    capture_output=True, timeout=6,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                exec_lines = [line for line in shortcut.read_bytes().splitlines()
                              if line.startswith(b"Exec=")]
                self.assertEqual(exec_lines, [f'Exec="{destination}/run.sh"'.encode("utf-8")])
                self.assertNotIn(b"@INSTALL_DIR@", shortcut.read_bytes())
                self.assertEqual((destination / "run.sh").read_bytes(), b"#!/bin/sh\nexit 27\n")


if __name__ == "__main__":
    unittest.main()
