"""Static source contract for desktop-only Debian packaging.

This does not configure CMake, build a candidate or install anything.
"""
from pathlib import Path
import re
import unittest

from linux_deb_desktop_acceptance import DESKTOP, ICON


ROOT = Path(__file__).resolve().parents[1]


class LinuxPackageTargetTests(unittest.TestCase):
    def setUp(self):
        text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        heading = "# Linux desktop integration and Debian package."
        self.block = text.split(heading, 1)[1].split("\nendif()", 1)[0]
        branches = self.block.strip().split("\nelse()\n", 1)
        self.assertEqual(len(branches), 2)
        self.desktop, self.core_only = branches

    def test_desktop_target_gates_menu_files_and_cpack(self):
        self.assertTrue(self.desktop.startswith("if(TARGET ${PROJECT_NAME})\n"))
        self.assertRegex(self.desktop, r'(?m)^\s*set\(CPACK_GENERATOR\s+"DEB"\)\s*$')
        self.assertRegex(self.desktop, r'(?m)^\s*include\(CPack\)\s*$')
        self.assertNotRegex(self.core_only, r"(?mi)^\s*(install|include)\s*\(")

    def test_menu_and_icon_destinations_match_archive_acceptance_paths(self):
        prefix = re.search(r'set\(CPACK_PACKAGING_INSTALL_PREFIX\s+"([^"]+)"\)', self.desktop)
        self.assertIsNotNone(prefix)
        files = dict(re.findall(r"install\(FILES\s+(\S+)\s+DESTINATION\s+(\S+)\)", self.desktop))
        for source, member in [
            ("packaging/linux/biofeedback.desktop", DESKTOP),
            ("resources/biofeedback.svg", ICON),
        ]:
            with self.subTest(source=source):
                self.assertTrue((ROOT / source).is_file())
                assembled = Path(prefix[1]) / files[source] / Path(source).name
                self.assertEqual(assembled.as_posix(), "/" + member)


if __name__ == "__main__":
    unittest.main()
