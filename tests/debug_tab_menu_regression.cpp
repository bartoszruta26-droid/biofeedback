#include "tab/DebugTab.hpp"
#include <QApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QTextEdit>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QSettings>
#include <QStringList>
#include <cassert>
#include <thread>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir preferencesDir;
    assert(preferencesDir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, preferencesDir.path());
    {
        QSettings preferences(QSettings::IniFormat, QSettings::UserScope,
                              QStringLiteral("Biofeedback"), QStringLiteral("DebugTab"));
        preferences.setFallbacksEnabled(false);
        preferences.setValue(QStringLiteral("view/autoScroll"), false);
        preferences.sync();
        assert(preferences.status() == QSettings::NoError);
    }
    tab::DebugTab tab;
    auto* filter = tab.findChild<QComboBox*>("diagnosticFilter");
    auto* log = tab.findChild<QTextEdit*>("diagnosticLog");
    auto* clear = tab.findChild<QPushButton*>("diagnosticClear");
    auto* exportButton = tab.findChild<QPushButton*>("diagnosticExport");
    auto* count = tab.findChild<QLabel*>("diagnosticMessageCount");
    auto* scroll = tab.findChild<QCheckBox*>("diagnosticAutoScroll");
    assert(filter && log && clear && exportButton && count && scroll);
    assert(!scroll->isChecked());
    assert(filter->currentData().toString() == QStringLiteral("ALL"));
    clear->click();
    assert(log->toPlainText().isEmpty() && tab.getMessageCount() == 0);
    assert(!clear->isEnabled() && !exportButton->isEnabled());
    tab.setMaxLines(3);
    tab.addDebugMessage("FIRST <b>literal</b>", "INFO");
    tab.addDebugMessage("SECOND", "ERROR");
    filter->setCurrentIndex(filter->findData("ERROR"));
    assert(log->toPlainText().contains("SECOND") && !log->toPlainText().contains("FIRST"));
    assert(tab.getMessageCount() == 2);
    tab.addDebugMessage("THIRD", "INFO");
    assert(count->text().contains("1 / 3"));
    filter->setCurrentIndex(filter->findData("ALL"));
    assert(log->toPlainText().contains("FIRST <b>literal</b>"));
    assert(log->toPlainText().contains("THIRD"));
    filter->setCurrentIndex(filter->findData("ERROR"));
    tab.addDebugMessage("FOURTH", "ERROR"); // evict hidden FIRST
    assert(count->text().contains("2 / 3"));
    tab.addDebugMessage("FIFTH", "INFO"); // evict visible SECOND
    assert(!log->toPlainText().contains("SECOND") && log->toPlainText().contains("FOURTH"));
    assert(count->text().contains("1 / 3"));
    QTemporaryDir directory;
    assert(directory.isValid());
    const QString path = directory.filePath("visible.txt");
    assert(tab.exportLogsToFile(path));
    QFile file(path);
    assert(file.open(QIODevice::ReadOnly));
    const auto contents = file.readAll();
    assert(contents.contains("FOURTH") && !contents.contains("FIFTH") && !contents.contains("SECOND"));
    assert(contents.contains("Visible messages: 1"));
    const int received = tab.getMessageCount();
    scroll->click();
    assert(tab.getMessageCount() == received); // changing presentation is not a log event
    {
        QSettings preferences(QSettings::IniFormat, QSettings::UserScope,
                              QStringLiteral("Biofeedback"), QStringLiteral("DebugTab"));
        preferences.setFallbacksEnabled(false);
        preferences.sync();
        assert(preferences.status() == QSettings::NoError);
        assert(preferences.allKeys() == QStringList{QStringLiteral("view/autoScroll")});
        assert(preferences.value(QStringLiteral("view/autoScroll")).toBool());
    }
    filter->setCurrentIndex(filter->findData("CRITICAL"));
    assert(!exportButton->isEnabled() && clear->isEnabled());
    std::thread producer([&tab]() { tab.addDebugMessage("ASYNC", "CRITICAL"); });
    producer.join();
    QApplication::processEvents();
    assert(log->toPlainText().contains("ASYNC") && exportButton->isEnabled());
    tab.setMaxLines(1);
    filter->setCurrentIndex(filter->findData("ALL"));
    assert(log->toPlainText().contains("ASYNC") && !log->toPlainText().contains("FIFTH"));
    clear->click();
    assert(log->toPlainText().isEmpty() && tab.getMessageCount() == 0);
    assert(!clear->isEnabled() && !exportButton->isEnabled());
}
