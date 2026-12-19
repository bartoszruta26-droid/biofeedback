#!/usr/bin/env python3
"""Exercise the diagnostic export encoding under a non-UTF-8 Qt locale."""
import re
import tempfile
import unittest
from pathlib import Path

from PyQt5.QtCore import QIODevice, QSaveFile, QTextCodec, QTextStream

SOURCE = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"


class DiagnosticUtf8ExportTests(unittest.TestCase):
    def test_preserves_exact_bytes_with_latin1_desktop_locale(self):
        source = SOURCE.read_text(encoding="utf-8")
        export = source.split("bool DebugTab::exportLogsToFile(", 1)[1].split(
            "\nvoid DebugTab::", 1
        )[0]
        setup = export.split("QTextStream out(&file);", 1)[1].split("out <<", 1)[0]
        codec = re.search(r'out\.setCodec\("([^"]+)"\);', setup)
        original = QTextCodec.codecForLocale()
        prior = QTextCodec.codecForName(b"ISO-8859-1")
        self.assertIsNotNone(prior)
        QTextCodec.setCodecForLocale(prior)
        try:
            for message in ("Zwykły wpis", "Zażółć gęślą jaźń", "Próba 🧪 — wynik"):
                with self.subTest(message=message), tempfile.TemporaryDirectory() as directory:
                    path = Path(directory) / "diagnostic.txt"
                    path.write_bytes(b"previous export")
                    file = QSaveFile(str(path))
                    self.assertTrue(file.open(QIODevice.WriteOnly | QIODevice.Text))
                    stream = QTextStream(file)
                    if codec:
                        stream.setCodec(codec.group(1).encode("ascii"))
                    stream << message
                    stream.flush()
                    self.assertEqual(stream.status(), QTextStream.Ok)
                    self.assertEqual(path.read_bytes(), b"previous export")
                    self.assertTrue(file.commit())
                    self.assertEqual(path.read_bytes(), message.encode("utf-8"))
        finally:
            QTextCodec.setCodecForLocale(original)


if __name__ == "__main__":
    unittest.main()
