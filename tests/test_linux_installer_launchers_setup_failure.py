import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from shutil import copyfile

INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class InstallerLauncherSetupTests(unittest.TestCase):
    def exercise(self, status, has_shortcut):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            home = root / "fixture-home"
            tools = root / "commands"
            bundle = root / "bundle"
            for path in (home, tools, bundle):
                path.mkdir()
            install = home / ".local/opt/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            log = root / "launcher-setup.log"
            copyfile(INSTALLER, bundle / "install.sh")
            for name in ("biofeedback", "run.sh", "uninstall.sh"):
                (bundle / name).write_bytes(b"synthetic bundle only\n")
            (bundle / "biofeedback.desktop.in").write_text("Exec=@INSTALL_DIR@/run.sh\n", encoding="utf-8")
            if has_shortcut:
                shortcut.parent.mkdir(parents=True)
                shortcut.write_text("unchanged previous shortcut\n", encoding="utf-8")
            command = tools / "chmod"
            command.write_text(
                '#!/bin/sh\nprintf "%s\\n" "$@" > "$FIXTURE_LOG"\n'
                'exit "$FIXTURE_STATUS"\n', encoding="utf-8"
            )
            command.chmod(0o755)
            env = dict(os.environ, HOME=str(home), PATH=f"{tools}{os.pathsep}{os.environ['PATH']}",
                       BIOFEEDBACK_INSTALL_DIR=str(install), FIXTURE_LOG=str(log), FIXTURE_STATUS=str(status))
            result = subprocess.run(["bash", str(bundle / "install.sh")], env=env, check=False,
                                    capture_output=True, encoding="utf-8", timeout=10)
            self.assertEqual(log.read_text(encoding="utf-8").splitlines(),
                             ["+x", "--", str(install / "run.sh"), str(install / "uninstall.sh")])
            self.assertEqual((install / "biofeedback").read_bytes(), b"synthetic bundle only\n")
            self.assertEqual(result.returncode, status)
            if status:
                self.assertIn(f"przygotowania launcherów (kod {status})", result.stderr)
                self.assertIn("Skrót nie został zaktualizowany", result.stderr)
                self.assertNotIn("Zainstalowano Biofeedback", result.stdout)
                if has_shortcut:
                    self.assertEqual(shortcut.read_text(encoding="utf-8"), "unchanged previous shortcut\n")
                else:
                    self.assertFalse(shortcut.exists())
            else:
                self.assertEqual(shortcut.read_text(encoding="utf-8"), f"Exec={install}/run.sh\n")
                self.assertIn("Zainstalowano Biofeedback", result.stdout)
                self.assertEqual(result.stderr, "")

    def test_failed_setup_preserves_or_leaves_absent_the_shortcut(self):
        for has_shortcut in (False, True):
            with self.subTest(has_shortcut=has_shortcut):
                self.exercise(27, has_shortcut)

    def test_success_updates_existing_shortcut(self):
        self.exercise(0, True)
