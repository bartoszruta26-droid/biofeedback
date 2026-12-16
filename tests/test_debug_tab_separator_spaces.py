"""Check diagnostic line breaks without opening a GUI or using real logs."""
from pathlib import Path
import re
from shutil import which
import subprocess
import tempfile
import unittest


DEBUG_TAB = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"


@unittest.skipUnless(which("g++"), "requires a C++17 compiler")
class DiagnosticSeparatorTest(unittest.TestCase):
    def test_supported_line_separators_become_spaces_not_visible_blocks(self):
        text = DEBUG_TAB.read_text(encoding="utf-8")
        match = re.search(
            r"auto singleLine = \[\]\(QString value, int limit\) \{[\s\S]*?\n\s*\};",
            text,
        )
        self.assertIsNotNone(match, "Diagnostic normalization lambda not found")
        cpp = r'''
#include <algorithm>
#include <cassert>
#include <string>
struct QChar {
    char16_t value;
    explicit QChar(char16_t ch) : value(ch) {}
};
struct QString {
    std::u16string text;
    QString left(int limit) const { return {text.substr(0, limit)}; }
    void replace(QChar from, QChar to) {
        std::replace(text.begin(), text.end(), from.value, to.value);
    }
};
''' + match.group(0) + r'''
int main() {
    // CRLF is two separators, not an empty extra block.
    assert(singleLine({u"Próba\r\nA\u2028B\u2029C\nD\rE"}, 4096).text
           == u"Próba  A B C D E");
    // Keep ordinary spaces and literal punctuation as supplied.
    assert(singleLine({u"[Próba  ą]\r\n[\u0141]"}, 64).text == u"[Próba  ą]  [Ł]");
}
'''
        with tempfile.TemporaryDirectory(prefix="diagnostic-separators-") as directory:
            root = Path(directory)
            source = root / "fixture.cpp"
            program = root / "fixture"
            source.write_text(cpp, encoding="utf-8")
            compiler = subprocess.run(
                ["g++", "-std=c++17", "-Wall", "-Wextra", source, "-o", program],
                cwd=root, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(compiler.returncode, 0, compiler.stderr)
            result = subprocess.run([program], cwd=root, capture_output=True, text=True, timeout=5)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
