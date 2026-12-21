#!/usr/bin/env python3
"""A linked launcher must not consume stdin while finding its own directory."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


WRAPPER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class LinkedLauncherInputTest(unittest.TestCase):
    def test_pipe_and_positioned_file_are_passed_through_to_the_bundle(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-linked-input-") as work:
            root = Path(work).resolve()
            bundle = root / "Pakiet próbny"
            links = root / "links"
            bundle.mkdir()
            links.mkdir()
            shutil.copyfile(WRAPPER, bundle / "run.sh")
            child = bundle / "biofeedback"
            child.write_text(
                "#!/usr/bin/env python3\nimport os, sys\n"
                "sys.stdout.buffer.write(sys.stdin.buffer.read())\n"
                "print(os.getcwd(), file=sys.stderr)\n", encoding="utf-8",
            )
            child.chmod(0o700)
            (links / "inner").symlink_to(Path("..") / bundle.name / "run.sh")
            linked = root / "fixture-link"
            linked.symlink_to(Path("links/inner"))
            env = {"HOME": str(root), "PATH": os.defpath, "LC_ALL": "C.UTF-8"}

            def run(**kwargs):
                result = subprocess.run(
                    ["bash", str(linked)], cwd=root, env=env,
                    capture_output=True, timeout=5, **kwargs,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, (str(bundle) + "\n").encode())
                return result.stdout

            # More than a pipe buffer; embedded NUL must survive unchanged.
            payload = (b"synthetic\r\n\x00" + bytes(range(256))) * 512
            self.assertEqual(run(input=payload), payload)
            source = root / "stdin-fixture"
            prefix = b"prefix already read\n"
            source.write_bytes(prefix + payload)
            with source.open("rb") as stream:
                stream.seek(len(prefix))
                self.assertEqual(run(stdin=stream), payload)
                self.assertEqual(stream.tell(), len(prefix) + len(payload))


if __name__ == "__main__":
    unittest.main()
