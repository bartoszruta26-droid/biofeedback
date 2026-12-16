"""Check the distinction between required package paths and ordinary resources."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import DIRECTORIES, EXECUTABLES, REGULAR, ROOT, problems


def build(path, include_root_readme):
    with tarfile.open(path, "w:gz") as bundle:
        for name in sorted(
            {ROOT, f"{ROOT}/resources/examples"}
            | {f"{ROOT}/{leaf}" for leaf in DIRECTORIES}
        ):
            member = tarfile.TarInfo(name)
            member.type = tarfile.DIRTYPE
            member.mode = 0o755
            bundle.addfile(member)
        names = {f"{ROOT}/{leaf}" for leaf in REGULAR}
        names |= {
            f"{ROOT}/resources/examples/README.txt",
            f"{ROOT}/resources/examples/Próba zestawu.txt",
        }
        if not include_root_readme:
            names.remove(f"{ROOT}/README.txt")
        for name in sorted(names):
            member = tarfile.TarInfo(name)
            member.mode = 0o755 if name in {f"{ROOT}/{n}" for n in EXECUTABLES} else 0o644
            content = b"synthetic package sample"
            member.size = len(content)
            bundle.addfile(member, io.BytesIO(content))


class ExtraResourcesTest(unittest.TestCase):
    def test_nested_examples_do_not_change_acceptance(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "complete.tar.gz"
            build(path, include_root_readme=True)
            self.assertEqual(list(problems(path)), [])

    def test_nested_readme_is_not_the_top_level_readme(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "missing-readme.tar.gz"
            build(path, include_root_readme=False)
            self.assertEqual(list(problems(path)), [f"{ROOT}/README.txt: missing"])
