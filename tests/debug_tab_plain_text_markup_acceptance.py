#!/usr/bin/env python3
"""Check the diagnostic text insertion contract without opening the application."""
import os
from pathlib import Path
import re
import unittest

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PyQt5.QtGui import QGuiApplication, QTextCharFormat, QTextCursor, QTextDocument

SOURCE = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"


class DiagnosticPlainTextTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QGuiApplication.instance() or QGuiApplication([])

    def test_rendering_keeps_angle_brackets_ampersands_and_placeholders_as_text(self):
        source = SOURCE.read_text(encoding="utf-8")
        begin = source.index("void DebugTab::appendVisibleEntry(QTextCursor& cursor")
        end = source.index("void DebugTab::removeFirstVisibleEntry(", begin)
        entry_renderer = source[begin:end]
        literal = re.search(
            r'cursor\.insertText\(QStringLiteral\("([^"]+)"\)'
            r'\.arg\(entry\.timestamp, entry\.type, entry\.message\), format\);',
            entry_renderer,
        )
        self.assertIsNotNone(literal, "the diagnostic renderer must insert plain text")
        self.assertIn("if (m_visibleCount != 0) cursor.insertBlock();", entry_renderer)
        document = QTextDocument()
        cursor = QTextCursor(document)
        expected = []
        for message in ("Próba <b>A</b> &amp; %1", "Próba <i>B</i> & %3"):
            if expected:
                cursor.insertBlock()
            values = {"1": "12:00:00.000", "2": "INFO", "3": message}
            text = re.sub(r"%([123])", lambda match: values[match[1]], literal[1])
            cursor.insertText(text, QTextCharFormat())
            expected.append("[12:00:00.000] [INFO] " + message)
        self.assertEqual(document.toPlainText(), "\n".join(expected))
        self.assertEqual(document.blockCount(), 2)
        altered = QTextDocument()
        QTextCursor(altered).insertHtml(expected[0])
        self.assertNotEqual(altered.toPlainText(), expected[0])


if __name__ == "__main__":
    unittest.main()
