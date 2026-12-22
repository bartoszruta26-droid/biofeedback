"""Check a blocked local installation destination without using the host's HOME."""
import subprocess
import tempfile
import unittest
from pathlib import Path

INSTALL = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class BlockedDestinationTests(unittest.TestCase):
    def test_existing_file_survives_and_explicit_retry_uses_the_selected_directory(self):
        for blocked in ("destination", "parent"):
            with self.subTest(blocked=blocked), tempfile.TemporaryDirectory() as tmp:
                work = Path(tmp)
                home, bundle, tools = (work / part for part in ("home", "bundle", "bin"))
                bundle.mkdir()
                tools.mkdir()
                (bundle / "install.sh").write_bytes(INSTALL.read_bytes())
                (bundle / "biofeedback").write_bytes(b"synthetic application bytes")
                (bundle / "run.sh").write_text("#!/bin/sh\n", encoding="utf-8")
                (bundle / "uninstall.sh").write_text("#!/bin/sh\n", encoding="utf-8")
                (bundle / "biofeedback.desktop.in").write_text("Path=@INSTALL_DIR@\n", encoding="utf-8")
                (tools / "id").write_text("#!/bin/sh\nprintf 'dialout\\n'\n", encoding="utf-8")
                (tools / "id").chmod(0o755)
                base = home / ".local/opt/biofeedback"
                base.mkdir(parents=True)
                blocker = base / "occupied"
                target = blocker if blocked == "destination" else blocker / "nested"
                blocker.write_bytes(b"previous independent file")
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                shortcut.parent.mkdir(parents=True)
                shortcut.write_bytes(b"previous local shortcut")
                env = {"HOME": str(home), "USER": "synthetic", "LC_ALL": "C",
                       "PATH": str(tools) + ":/usr/bin:/bin",
                       "BIOFEEDBACK_INSTALL_DIR": str(target)}
                def run():
                    return subprocess.run(["bash", str(bundle / "install.sh")],
                                          cwd=work, env=env, capture_output=True,
                                          encoding="utf-8", timeout=10, check=False)
                result = run()
                self.assertNotEqual(result.returncode, 0, result)
                self.assertIn(str(blocker), result.stderr)
                self.assertIn("Nie przygotowano katalogów instalacji i skrótu (kod 1). Nie rozpoczęto kopiowania pakietu.", result.stderr)
                self.assertNotIn("Zainstalowano", result.stdout)
                self.assertEqual(blocker.read_bytes(), b"previous independent file")
                self.assertEqual(shortcut.read_bytes(), b"previous local shortcut")
                self.assertFalse((base / "biofeedback").exists())
                blocker.rename(base / "kept")
                result = run()
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual((target / "biofeedback").read_bytes(), b"synthetic application bytes")
                self.assertEqual(shortcut.read_text(encoding="utf-8"), f"Path={target}\n")
                self.assertEqual((base / "kept").read_bytes(), b"previous independent file")
