#!/usr/bin/env python3
"""Probe Desktop menu labels at large text sizes in an isolated PyQt5 window."""
import os
from pathlib import Path
import re

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PyQt5.QtCore import QPoint
from PyQt5.QtWidgets import QApplication, QMainWindow

root = Path(__file__).resolve().parents[1]
source = (root / "src/gui/MainWindow.cpp").read_text(encoding="utf-8")
menus = re.findall(r'QMenu\*\s+(\w+)\s*=\s*bar->addMenu\(tr\("([^"]+)"\)\);', source)
assert len(menus) == 3, "expected the three main navigation menus"
actions = re.findall(r'\b\w+\s*=\s*(\w+)->addAction\(tr\("([^"]+)"\)\);', source)
app = QApplication([])

for pixels in (13, 20, 26):
    window = QMainWindow()
    window.resize(480, 240)
    bar = window.menuBar()
    bar.setNativeMenuBar(False)
    font = bar.font()
    font.setPixelSize(pixels)
    bar.setFont(font)
    items = {}
    for key, label in menus:
        menu = bar.addMenu(label)
        menu.setFont(font)
        items[key] = menu
    for key, label in actions:
        if key in items:
            items[key].addAction(label)
    window.show()
    app.processEvents()
    last_right = -1
    for menu in items.values():
        size = bar.actionGeometry(menu.menuAction())
        assert size.isValid() and bar.rect().contains(size), "menu heading does not fit"
        assert size.left() > last_right, "menu headings overlap"
        last_right = size.right()
        menu.popup(window.mapToGlobal(QPoint(10, bar.height())))
        app.processEvents()
        for action in menu.actions():
            row = menu.actionGeometry(action)
            plain = action.text().replace("&", "")
            assert row.isValid() and menu.rect().contains(row), "menu row does not fit"
            assert row.width() >= menu.fontMetrics().horizontalAdvance(plain), "menu row too narrow for its label"
            assert row.height() >= menu.fontMetrics().height(), "menu row too short for its label"
        menu.close()
    window.close()
    print(f"menu geometry fits with {pixels}px text")
