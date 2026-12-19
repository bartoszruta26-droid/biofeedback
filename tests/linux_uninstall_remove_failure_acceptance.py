#!/usr/bin/env python3
"""Exercise a failed removal with disposable paths and a recording rm."""
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UninstallRemovalFailureTests(unittest.TestCase):
    def test_application_or_shortcut_failure_stops_and_never_reports_success(self):
        for failure in ("application", "shortcut"):
            with self.subTest(failure=failure), tempfile.TemporaryDirectory() as work:
                home = Path(work).resolve()
                install = home / ".local/opt/biofeedback"
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                data = home / ".local/share/biofeedback/data"
                tools = home / "tools"
                for folder in (install, shortcut.parent, data, tools):
                    folder.mkdir(parents=True)
                marker = data / "fixture.txt"
                marker.write_bytes(b"fixture data\n")
                shortcut.write_text("fixture shortcut", encoding="utf-8")
                rm = tools / "rm"
                rm.write_text(
                    "#!/bin/bash\n"
                    "target=${!#}\n"
                    "printf '%s\\n' \"$target\" >> \"$FIXTURE_LOG\"\n"
                    "if [[ \"$target\" == \"$FIXTURE_FAIL\" ]]; then\n"
                    "  printf 'fixture remove refused\\n' >&2; exit 23\n"
                    "fi\n"
                    "if [[ \"$target\" != \"$FIXTURE_INSTALL\" ]]; then exit 29; fi\n"
                    "exec /usr/bin/rm \"$@\"\n",
                    encoding="utf-8",
                )
                rm.chmod(0o700)
                log = home / "calls"
                result = subprocess.run(
                    ["bash", str(SCRIPT)], cwd=home, capture_output=True,
                    input="", text=True, timeout=5,
                    env={"HOME":str(home), "PATH":str(tools)+":/usr/bin:/bin",
                         "BIOFEEDBACK_REMOVE_DATA":"1", "LC_ALL":"C",
                         "FIXTURE_LOG":str(log), "FIXTURE_INSTALL":str(install),
                         "FIXTURE_FAIL":str(install if failure=="application" else shortcut)},
                )
                self.assertEqual(result.returncode, 23, result)
                self.assertIn("fixture remove refused", result.stderr)
                self.assertNotIn("Usunięto", result.stdout)
                self.assertEqual(marker.read_bytes(), b"fixture data\n")
                self.assertTrue(shortcut.is_file())
                self.assertEqual(install.exists(), failure=="application")
                expected = [str(install)] if failure=="application" else [str(install), str(shortcut)]
                self.assertEqual(log.read_text().splitlines(), expected)


    def test_confirmed_data_removal_failure_reports_possible_partial_result(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-syntetyczna-próba-") as work:
            home = Path(work).resolve()
            install = home / ".local/opt/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            data = home / ".local/share/biofeedback/data"
            tools = home / "tools"
            for folder in (install, shortcut.parent, data, tools):
                folder.mkdir(parents=True)
            marker = data / "fixture.txt"
            marker.write_bytes(b"fixture data\n")
            shortcut.write_text("fixture shortcut", encoding="utf-8")
            log = home / "calls"
            rm = tools / "rm"
            rm.write_text(
                "#!/bin/bash\n"
                "target=${!#}\n"
                "printf '%s\\n' \"$target\" >> \"$FIXTURE_LOG\"\n"
                "if [[ \"$target\" == \"$FIXTURE_DATA\" ]]; then exit 23; fi\n"
                "if [[ \"$target\" != \"$FIXTURE_INSTALL\" && \"$target\" != \"$FIXTURE_SHORTCUT\" ]]; then exit 29; fi\n"
                "exit 0\n",
                encoding="utf-8",
            )
            rm.chmod(0o700)
            result = subprocess.run(
                ["bash", str(SCRIPT)], cwd=home, capture_output=True,
                input="USUŃ DANE POMIAROWE\n", encoding="utf-8", timeout=5,
                env={"HOME": str(home), "PATH": str(tools) + ":/usr/bin:/bin",
                     "BIOFEEDBACK_REMOVE_DATA": "1", "LC_ALL": "C",
                     "FIXTURE_LOG": str(log), "FIXTURE_DATA": str(data),
                     "FIXTURE_INSTALL": str(install), "FIXTURE_SHORTCUT": str(shortcut)},
            )
            self.assertEqual(result.returncode, 23, result)
            self.assertNotIn("Usunięto", result.stdout)
            self.assertIn("Nie udało się usunąć całego katalogu danych (kod 23)", result.stderr)
            self.assertIn("Część plików mogła już zostać usunięta", result.stderr)
            self.assertEqual(log.read_text(encoding="utf-8").splitlines(),
                             [str(install), str(shortcut), str(data)])
            self.assertEqual(marker.read_bytes(), b"fixture data\n")


if __name__ == "__main__":
    unittest.main()
