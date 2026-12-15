"""Exercise three portable tar header formats without extracting the fixture."""
from pathlib import Path
from tempfile import TemporaryDirectory
import io
import tarfile
import unittest

from linux_bundle_acceptance import DIRECTORIES, EXECUTABLES, REGULAR, ROOT, problems


class PortableTarFormatsTest(unittest.TestCase):
    def test_layout_checks_accept_gnu_ustar_and_pax(self):
        for fmt in (tarfile.GNU_FORMAT, tarfile.USTAR_FORMAT, tarfile.PAX_FORMAT):
            with self.subTest(format=fmt), TemporaryDirectory() as temp:
                path = Path(temp) / "fixture.tar.gz"
                data = b"synthetic content, not a program\n"
                with tarfile.open(path, "w:gz", format=fmt) as archive:
                    for name in (ROOT, *(f"{ROOT}/{x}" for x in sorted(DIRECTORIES))):
                        member = tarfile.TarInfo(name)
                        member.type = tarfile.DIRTYPE
                        archive.addfile(member)
                    fields = sorted(REGULAR)
                    for name in fields:
                        member = tarfile.TarInfo(f"{ROOT}/{name}")
                        member.size = len(data)
                        member.mode = 0o755 if name in EXECUTABLES else 0o644
                        if fmt == tarfile.PAX_FORMAT:
                            member.pax_headers = {"comment": "fixture metadata only"}
                        archive.addfile(member, io.BytesIO(data))
                    optional = tarfile.TarInfo(f"{ROOT}/resources/{'a' * 74}/{'b' * 70}.txt")
                    optional.size = len(data)
                    archive.addfile(optional, io.BytesIO(data))
                self.assertEqual(list(problems(path)), [])


if __name__ == "__main__":
    unittest.main()
