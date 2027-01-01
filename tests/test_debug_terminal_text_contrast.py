"""Static sRGB contrast of diagnostic log colors; not a rendered Qt audit."""
from pathlib import Path
import re
import unittest


SOURCE = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"


def luminance(rgb):
    # WCAG 2.2 relative luminance: https://www.w3.org/TR/WCAG22/#dfn-relative-luminance
    def linear(channel):
        value = channel / 255
        return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4
    return sum(weight * linear(channel) for weight, channel in zip((0.2126, 0.7152, 0.0722), rgb))


class DebugTerminalTextContrast(unittest.TestCase):
    def test_declared_foregrounds_against_declared_terminal_background(self):
        source = SOURCE.read_text(encoding="utf-8")
        stylesheet = source.split("m_debugTerminal->setStyleSheet(", 1)[1].split(");", 1)[0]
        background = re.search(r"background-color:\s*#([0-9a-fA-F]{6});", stylesheet)
        self.assertIsNotNone(background)
        bg = bytes.fromhex(background.group(1))

        fn = source.split("QColor DebugTab::getMessageColor", 1)[1].split("\n}", 1)[0]
        colors = re.findall(r"return QColor\((\d+),\s*(\d+),\s*(\d+)\);", fn)
        self.assertGreaterEqual(len(colors), 6)
        for channels in colors:
            fg = tuple(map(int, channels))
            with self.subTest(foreground=fg):
                self.assertTrue(all(0 <= channel <= 255 for channel in fg))
                low, high = sorted((luminance(bg), luminance(fg)))
                ratio = (high + 0.05) / (low + 0.05)
                self.assertGreaterEqual(ratio, 4.5, f"{fg} has {ratio:.2f}:1 against the terminal")
