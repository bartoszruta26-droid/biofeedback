"""A neutral, empty resource directory survives staging in a fictional home."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class LinuxInstallerResourceDirectory(unittest.TestCase):
    def test_staging_retains_nested_resources_and_an_empty_sibling(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-resources-fixture-") as directory:
            work = Path(directory)
            home, bundle, bin_dir = (work / name for name in ("home", "bundle", "bin"))
            for path in (home, bundle, bin_dir):
                path.mkdir()
            fake_id = bin_dir / "id"
            fake_id.write_text("#!/bin/sh\nprintf '%s\\n' dialout\n", encoding="utf-8")
            fake_id.chmod(0o700)
            shutil.copyfile(INSTALLER, bundle / "install.sh")
            for name in ("biofeedback", "run.sh", "uninstall.sh"):
                (bundle / name).write_text("#!/bin/sh\nexit 23\n", encoding="utf-8")
            (bundle / "biofeedback.desktop.in").write_text(
                '[Desktop Entry]\nType=Application\nName=Fixture\nExec="@INSTALL_DIR@/run.sh"\n',
                encoding="utf-8",
            )
            empty = Path("resources") / "empty-examples"
            sample = Path("resources") / "examples" / "Próba.txt"
            (bundle / empty).mkdir(parents=True)
            (bundle / sample).parent.mkdir()
            (bundle / sample).write_bytes(b"fictional fixture\r\n")
            output = home / ".local/opt/biofeedback"

            completed = subprocess.run(
                ["/bin/bash", str(bundle / "install.sh")], cwd=work,
                env={"HOME": str(home), "USER": "fixture", "PATH": f"{bin_dir}:/usr/bin:/bin"},
                capture_output=True, text=True, encoding="utf-8", timeout=6,
            )

            self.assertEqual(completed.returncode, 0, completed.stderr)
            self.assertTrue((output / empty).is_dir())
            self.assertEqual(list((output / empty).iterdir()), [])
            self.assertEqual((output / sample).read_bytes(), b"fictional fixture\r\n")
            self.assertEqual((bundle / sample).read_bytes(), b"fictional fixture\r\n")


if __name__ == "__main__":
    unittest.main()
