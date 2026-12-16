"""Static regression: package metadata and generated header use one version source."""
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[1]


class BuildVersionMetadataTests(unittest.TestCase):
    def test_generated_header_and_deb_derive_version_from_cmake_project(self):
        cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
        template = (ROOT / "include/core/Version.hpp.in").read_text(encoding="utf-8")
        self.assertRegex(cmake, r"(?m)^project\(biofeedback VERSION [0-9]+\.[0-9]+\.[0-9]+ LANGUAGES CXX\)$")
        self.assertEqual(len(re.findall(r'(?m)^\s*set\(CPACK_PACKAGE_VERSION\b[^\n]*', cmake)), 1)
        self.assertIn("set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})", cmake)
        self.assertIn('#define BIOFEEDBACK_BUILD_VERSION "@PROJECT_VERSION@"', template)
        self.assertRegex(cmake, r'(?ms)^configure_file\(\s*"[^"]+/include/core/Version\.hpp\.in"\s+"[^"]+/generated/core/Version\.hpp"\s+@ONLY\)')


if __name__ == "__main__":
    unittest.main()
