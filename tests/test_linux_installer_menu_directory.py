#!/usr/bin/env python3
"""An unusable menu directory must stop the local installer before copying."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class InstallerMenuDirectoryTest(unittest.TestCase):
    def test_file_in_place_of_menu_directory_leaves_previous_payload_untouched(self):
        installer = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"
        with tempfile.TemporaryDirectory(prefix="biofeedback-menu-dir-") as temp:
            root = Path(temp)
            home, bundle, stubs = (root / name for name in ("home", "bundle", "stubs"))
            bundle.mkdir()
            stubs.mkdir()
            dest = home / ".local/opt/biofeedback"
            dest.mkdir(parents=True)
            prior = dest / "fixture-payload"
            prior.write_bytes(b"old synthetic bytes\n")
            program = dest / "biofeedback"
            program.write_bytes(b"old synthetic program bytes\n")
            apps = home / ".local/share/applications"
            apps.parent.mkdir(parents=True)
            apps.write_bytes(b"synthetic directory blocker\n")
            shutil.copyfile(installer, bundle / "install.sh")
            for name, contents in (
                ("biofeedback", "new synthetic program bytes\n"),
                ("fixture-payload", "new synthetic bytes\n"),
                ("run.sh", "#!/bin/sh\nexit 0\n"),
                ("uninstall.sh", "#!/bin/sh\nexit 0\n"),
                ("biofeedback.desktop.in", '[Desktop Entry]\nType=Application\nExec="@INSTALL_DIR@/run.sh"\n'),
            ):
                (bundle / name).write_text(contents)
            for name, script in (
                ("cp", '#!/bin/sh\nprintf "copy\\n" >> "$COPY_TRACE"\nexec /bin/cp "$@"\n'),
                ("id", "#!/bin/sh\nprintf 'dialout\\n'\n"),
            ):
                stub = stubs / name
                stub.write_text(script)
                stub.chmod(0o700)
            trace = root / "copies"
            env = {"HOME":str(home), "USER":"fixture", "LC_ALL":"C.UTF-8",
                   "PATH":str(stubs)+os.pathsep+"/usr/bin:/bin", "COPY_TRACE":str(trace)}

            def install():
                return subprocess.run(["bash", str(bundle / "install.sh")], env=env, cwd=root,
                                      capture_output=True, text=True, timeout=5)

            failed = install()
            self.assertNotEqual(failed.returncode, 0)
            self.assertIn("applications", failed.stderr)
            self.assertIn("Nie przygotowano katalogów instalacji i skrótu (kod 1). Nie rozpoczęto kopiowania pakietu.", failed.stderr)
            self.assertNotIn("Zainstalowano Biofeedback", failed.stdout)
            self.assertEqual(apps.read_bytes(), b"synthetic directory blocker\n")
            self.assertEqual(prior.read_bytes(), b"old synthetic bytes\n")
            self.assertEqual(program.read_bytes(), b"old synthetic program bytes\n")
            self.assertFalse(trace.exists())

            apps.unlink()
            completed = install()
            self.assertEqual(completed.returncode, 0, completed.stderr)
            self.assertIn("Zainstalowano Biofeedback", completed.stdout)
            self.assertTrue((apps / "biofeedback.desktop").is_file())
            self.assertEqual(prior.read_bytes(), b"new synthetic bytes\n")
            self.assertEqual(program.read_bytes(), b"new synthetic program bytes\n")
            self.assertEqual(trace.read_text().splitlines(), ["copy"])


if __name__ == "__main__":
    unittest.main()
