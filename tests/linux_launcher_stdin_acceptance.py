#!/usr/bin/env python3
"""Check that the Linux launcher leaves the child's standard input intact."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


WRAPPER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class LinuxLauncherInputAcceptance(unittest.TestCase):
    def test_pipe_bytes_and_empty_input_reach_only_the_child(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-launch-input-") as work:
            root = Path(work)
            bundle = root / "pakiet próbny"
            bundle.mkdir()
            shutil.copyfile(WRAPPER, bundle / "run.sh")
            child = bundle / "biofeedback"
            child.write_text(
                "#!/usr/bin/env python3\n"
                "import sys\n"
                "data = sys.stdin.buffer.read()\n"
                "sys.stdout.buffer.write(data)\n"
                "print(f'fixture bytes: {len(data)}', file=sys.stderr)\n",
                encoding="utf-8",
            )
            child.chmod(0o700)
            for data in (b"", "Fikcyjna próba\r\n".encode() + b"\x00tail"):
                with self.subTest(length=len(data)):
                    result = subprocess.run(
                        ["bash", str(bundle / "run.sh")], cwd=root, input=data,
                        env={"HOME": str(root), "PATH": "/usr/bin:/bin", "LC_ALL": "C.UTF-8"},
                        capture_output=True, timeout=5,
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(result.stdout, data)
                    self.assertEqual(result.stderr, f"fixture bytes: {len(data)}\n".encode())


if __name__ == "__main__":
    unittest.main()
