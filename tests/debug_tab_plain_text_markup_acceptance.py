#!/usr/bin/env python3
"""Check the diagnostic text insertion contract without opening the application."""
import os
from pathlib import Path
import re
import unittest

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PyQt5.QtGui import QColor, QGuiApplication, QTextCharFormat, QTextCursor, QTextDocument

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

    def test_fragment_color_does_not_bleed_into_the_next_diagnostic_record(self):
        source = SOURCE.read_text(encoding="utf-8")
        begin = source.index("void DebugTab::appendVisibleEntry(QTextCursor& cursor")
        end = source.index("void DebugTab::removeFirstVisibleEntry(", begin)
        renderer = source[begin:end]
        self.assertIn("if (m_visibleCount != 0) cursor.insertBlock();", renderer)
        self.assertRegex(renderer, r"format\.setForeground\(getMessageColor\(entry\.type\)\);")
        self.assertRegex(renderer, r"cursor\.insertText\([^;]+, format\);")

        # Synthetic colors only. Check QTextDocument fragments, not visual contrast.
        colors = {"INFO": QColor("#17496d"), "CRITICAL": QColor("#8a2237")}
        for order in (("INFO", "CRITICAL", "INFO"), ("CRITICAL", "INFO", "CRITICAL")):
            with self.subTest(order=order):
                document = QTextDocument()
                cursor = QTextCursor(document)
                expected_texts = []
                for i, category in enumerate(order):
                    if i:
                        cursor.insertBlock()
                    style = QTextCharFormat()
                    style.setForeground(colors[category])
                    text = f"[11:22:33.444] [{category}] Łódź • próba {i + 1}"
                    cursor.insertText(text, style)
                    expected_texts.append(text)

                self.assertEqual(document.blockCount(), len(order))
                block = document.begin()
                for category, expected in zip(order, expected_texts):
                    self.assertTrue(block.isValid())
                    fragment = block.begin().fragment()
                    self.assertTrue(fragment.isValid())
                    self.assertEqual(fragment.text(), expected)
                    self.assertEqual(fragment.charFormat().foreground().color(), colors[category])
                    block = block.next()
                self.assertFalse(block.isValid())


if __name__ == "__main__":
    unittest.main()
