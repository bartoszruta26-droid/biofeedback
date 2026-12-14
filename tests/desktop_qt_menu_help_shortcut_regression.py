#!/usr/bin/env python3
"""Isolated PyQt5 check of the Desktop About menu's keyboard wiring."""
import os
from pathlib import Path
import re
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PyQt5.QtCore import QPoint, Qt
from PyQt5.QtGui import QKeySequence
from PyQt5.QtTest import QTest
from PyQt5.QtWidgets import QApplication, QLineEdit, QMainWindow


def main():
    root = Path(__file__).resolve().parents[1]
    source = (root / "src/gui/MainWindow.cpp").read_text(encoding="utf-8")
    menu_label = re.search(r'QMenu\* helpMenu = bar->addMenu\(tr\("([^"]+)"\)\);', source)
    about_label = re.search(r'm_actionAbout = helpMenu->addAction\(tr\("([^"]+)"\)\);', source)
    key_name = re.search(r"m_actionAbout->setShortcut\(QKeySequence::(\w+)\);", source)
    handler = re.search(r"connect\(m_actionAbout, &QAction::triggered, this, &MainWindow::(\w+)\);", source)
    assert menu_label and about_label and key_name and handler
    assert key_name.group(1) == "HelpContents", "About must use Qt's standard Help shortcut"
    assert handler.group(1) == "showAbout", "About must route to the About handler"

    app = QApplication([])
    window = QMainWindow()
    window.menuBar().setNativeMenuBar(False)
    field = QLineEdit(window)
    window.setCentralWidget(field)
    menu = window.menuBar().addMenu(menu_label.group(1))
    action = menu.addAction(about_label.group(1))
    action.setShortcut(QKeySequence(QKeySequence.HelpContents))
    calls = []
    action.triggered.connect(lambda: calls.append("about"))
    window.resize(320, 160)
    window.show()

    def focus_main():
        window.activateWindow()
        field.setFocus()
        app.processEvents()
        assert field.hasFocus(), "the fixture needs focus on the main window"

    def open_menu():
        menu.popup(window.mapToGlobal(QPoint(10, window.menuBar().height())))
        menu.setActiveAction(action)
        app.processEvents()
        assert menu.isVisible()

    focus_main()
    open_menu()
    QTest.keyClick(menu, Qt.Key_Escape)
    app.processEvents()
    assert not menu.isVisible() and calls == [], "Esc must dismiss without activating About"

    open_menu()
    QTest.keyClick(menu, Qt.Key_Return)
    app.processEvents()
    assert not menu.isVisible() and calls == ["about"], "Enter must activate About once"

    focus_main()
    # Do not assume the same native key mapping on every platform.
    if action.shortcut() == QKeySequence(Qt.Key_F1):
        QTest.keyClick(field, Qt.Key_F1)
        app.processEvents()
        assert calls == ["about", "about"], "F1 must activate About once with the menu closed"
        print("Esc, Enter and the platform's F1 shortcut passed in the Qt fixture")
    else:
        print("Esc and Enter passed; this Qt profile does not bind HelpContents to F1")
    window.close()


if __name__ == "__main__":
    sys.exit(main())
