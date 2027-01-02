#include "tab/DebugTab.hpp"
#include "gui/TabTools.hpp"
#include <QApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QTextEdit>
#include <QTextDocument>
#include <QComboBox>
#include <QLineEdit>
#include <QKeySequence>
#include <QShortcut>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QSettings>
#include <QStringList>
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include <QTextCodec>
#endif
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <chrono>
#include <QTimer>
#include <QEvent>
#include <thread>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    {
        QTabWidget tabs;
        auto* first = new QWidget;
        auto* second = new QWidget;
        tabs.addTab(first, "First");
        tabs.addTab(second, "Second");
        QMenu tools;
        auto* button = new QPushButton("Reset", first);
        button->setObjectName("reset");
        button->setCheckable(true);
        auto* picker = new QToolButton(second);
        picker->setObjectName("files");
        auto* files = new QMenu(picker);
        auto* load = files->addAction("Load");
        auto* save = files->addAction("Save");
        picker->setMenu(files);
        int clicks = 0, loads = 0, saves = 0;
        QObject::connect(button, &QPushButton::clicked, [&] { ++clicks; });
        QObject::connect(load, &QAction::triggered, [&] { ++loads; });
        QObject::connect(save, &QAction::triggered, [&] { ++saves; });
        gui::moveToTools(&tools, &tabs, first, "reset");
        gui::moveToTools(&tools, &tabs, second, "files");
        const auto actions = tools.actions();
        assert(button->isHidden() && picker->isHidden() && actions.size() == 3);
        assert(actions[0]->isVisible() && !actions[1]->isVisible());
        actions[0]->trigger();
        assert(clicks == 1 && actions[0]->isChecked() && button->isChecked());
        button->setChecked(false);
        assert(!actions[0]->isChecked());
        button->setEnabled(false);
        actions[0]->trigger();
        assert(clicks == 1 && !actions[0]->isChecked());
        tabs.setCurrentWidget(second);
        assert(!actions[0]->isVisible() && actions[1]->isVisible());
        save->setEnabled(false);
        QMetaObject::invokeMethod(&tools, "aboutToShow");
        assert(actions[1]->isEnabled() && !actions[2]->isEnabled());
        actions[1]->trigger();
        assert(loads == 1 && saves == 0);
        second->setEnabled(false);
        actions[1]->trigger();
        assert(loads == 1);
        second->setEnabled(true);
        save->setEnabled(true);
        QMetaObject::invokeMethod(&tools, "aboutToShow");
        actions[2]->trigger();
        assert(saves == 1 && loads == 1);
    }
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
    assert(log && log->accessibleName() == QStringLiteral("Dziennik diagnostyczny"));
    assert(log->isReadOnly());
    auto* clear = tab.findChild<QPushButton*>("diagnosticClear");
    auto* exportButton = tab.findChild<QPushButton*>("diagnosticExport");
    auto* count = tab.findChild<QLabel*>("diagnosticMessageCount");
    auto* scroll = tab.findChild<QCheckBox*>("diagnosticAutoScroll");
    assert(filter && log && clear && exportButton && count && scroll);
    // Human-readable Polish labels must not replace the machine filter codes.
    assert(filter->count() == 11);
    const QStringList expectedCodes{QStringLiteral("ALL"), QStringLiteral("INFO"), QStringLiteral("ERROR"), QStringLiteral("WARNING"), QStringLiteral("DATA"), QStringLiteral("SERIAL"), QStringLiteral("ARDUINO"), QStringLiteral("DEBUG"), QStringLiteral("VERBOSE"), QStringLiteral("CRITICAL"), QStringLiteral("OTHER")};
    const QStringList expectedLabels{QStringLiteral("Wszystkie"), QStringLiteral("Informacje (INFO)"), QStringLiteral("Błędy (ERROR)"), QStringLiteral("Ostrzeżenia (WARNING)"), QStringLiteral("Dane (DATA)"), QStringLiteral("Port szeregowy (SERIAL)"), QStringLiteral("Arduino (ARDUINO)"), QStringLiteral("Debugowanie (DEBUG)"), QStringLiteral("Szczegóły (VERBOSE)"), QStringLiteral("Błędy krytyczne (CRITICAL)"), QStringLiteral("Inne")};
    for (int i = 0; i < expectedCodes.size(); ++i) {
        assert(filter->itemData(i).toString() == expectedCodes.at(i));
        assert(filter->itemText(i) == expectedLabels.at(i));
        assert(filter->findData(expectedCodes.at(i)) == i);
    }
    assert(!scroll->accessibleDescription().isEmpty());
    assert(scroll->accessibleDescription() == scroll->toolTip());
    const QString logStyle = log->styleSheet();
    const auto focusRule = logStyle.indexOf(QStringLiteral("QTextEdit:focus"));
    assert(focusRule >= 0);
    assert(logStyle.left(focusRule).contains(QStringLiteral("border: 2px solid #3e3e3e;")));
    assert(logStyle.mid(focusRule).contains(QStringLiteral("border: 2px solid #93c5fd;")));
    const auto labels = tab.findChildren<QLabel*>();
    bool filterMnemonicFound = false;
    for (const auto* label : labels) {
        if (label->buddy() == filter && label->text().startsWith(QStringLiteral("&F")))
            filterMnemonicFound = true;
    }
    assert(filterMnemonicFound);
    assert(clear->accessibleDescription() == QStringLiteral("Usuń wszystkie wiadomości z bieżącej historii diagnostycznej, także ukryte przez filtr"));
    assert(exportButton->accessibleDescription() == QStringLiteral("Zapisz tylko wiadomości widoczne po zastosowaniu filtra"));
    assert(!scroll->isChecked());
    assert(filter->currentData().toString() == QStringLiteral("ALL"));
    clear->click();
    assert(log->toPlainText().isEmpty() && tab.getMessageCount() == 0);
    assert(!clear->isEnabled() && !exportButton->isEnabled());
    assert(log->placeholderText() == QStringLiteral("Brak wpisów diagnostycznych."));
    auto* textFilter = tab.findChild<QLineEdit*>("diagnosticTextFilter");
    assert(textFilter && textFilter->text().isEmpty());
    auto* findLog = tab.findChild<QShortcut*>("diagnosticFindText");
    assert(findLog && findLog->key() == QKeySequence(QKeySequence::Find));
    assert(findLog->context() == Qt::WidgetWithChildrenShortcut);
    assert(filter->accessibleDescription() == QStringLiteral("Zawęża widok do wybranego typu wiadomości. Nie usuwa ukrytych wpisów."));
    assert(textFilter->accessibleDescription() == QStringLiteral("Działa razem z filtrem typu. Wyczyszczenie pola nie usuwa wpisów."));
    tab.setMaxLines(3);
    tab.addDebugMessage("SYNTHETIC-ALPHA", "INFO");
    tab.addDebugMessage("SYNTHETIC-ALPHA", "ERROR");
    tab.addDebugMessage("SYNTHETIC-BETA", "ERROR");
    textFilter->setText("  alpha  ");
    assert(count->text().contains("2 / 3") && !log->toPlainText().contains("BETA"));
    filter->setCurrentIndex(filter->findData("ERROR"));
    assert(count->text().contains("1 / 3") && log->toPlainText().contains("ALPHA"));
    tab.addDebugMessage("SYNTHETIC-GAMMA", "ERROR"); // evict hidden INFO
    assert(count->text().contains("1 / 3"));
    tab.addDebugMessage("SYNTHETIC-DELTA", "INFO"); // evict visible ERROR
    assert(count->text().contains("0 / 3") && !exportButton->isEnabled());
    assert(clear->isEnabled() && log->toPlainText().isEmpty());
    assert(log->placeholderText() == QStringLiteral("Żaden wpis nie pasuje do filtrów."));
    textFilter->clear();
    assert(count->text().contains("2 / 3") && exportButton->isEnabled());
    filter->setCurrentIndex(filter->findData("ALL"));
    assert(count->text().contains("3 / 3"));
    clear->click();
    assert(log->toPlainText().isEmpty());
    assert(log->placeholderText() == QStringLiteral("Brak wpisów diagnostycznych."));
    // The rebuilt "Other" view combines severity and case-insensitive text.
    tab.addDebugMessage("FIXTURE-ALPHA-KNOWN", "INFO");
    tab.addDebugMessage("FIXTURE-ALPHA-CUSTOM", "CUSTOM");
    tab.addDebugMessage("FIXTURE-BETA-OTHER", "OTHER");
    filter->setCurrentIndex(filter->findData("OTHER"));
    assert(count->text().contains("2 / 3") && !log->toPlainText().contains("KNOWN"));
    textFilter->setText("  alpha  ");
    assert(count->text().contains("1 / 3") && log->toPlainText().contains("CUSTOM"));
    assert(!log->toPlainText().contains("BETA"));
    filter->setCurrentIndex(filter->findData("ALL"));
    assert(count->text().contains("2 / 3") && log->toPlainText().contains("KNOWN"));
    textFilter->clear();
    clear->click();
    // Growing/repeating the retention limit must not rebuild the document.
    tab.setMaxLines(3);
    tab.addDebugMessage("HIDDEN-OLD", "INFO");
    tab.addDebugMessage("VISIBLE-NEW", "ERROR");
    filter->setCurrentIndex(filter->findData("ERROR"));
    int documentChanges = 0;
    const auto connection = QObject::connect(log->document(), &QTextDocument::contentsChanged,
        &tab, [&] { ++documentChanges; });
    const auto visible = log->toPlainText();
    tab.setMaxLines(10);
    tab.setMaxLines(10);
    tab.setMaxLines(2);
    assert(documentChanges == 0 && log->toPlainText() == visible);
    tab.setMaxLines(1); // only the filtered-out INFO is evicted
    assert(documentChanges == 0 && log->toPlainText() == visible);
    assert(count->text().contains("1 / 1"));
    filter->setCurrentIndex(filter->findData("ALL"));
    assert(!log->toPlainText().contains("HIDDEN-OLD"));
    assert(log->toPlainText().contains("VISIBLE-NEW"));
    tab.setMaxLines(3);
    tab.addDebugMessage("SECOND-VISIBLE", "ERROR");
    documentChanges = 0;
    tab.setMaxLines(1); // a displayed entry is evicted
    assert(documentChanges > 0);
    assert(!log->toPlainText().contains("VISIBLE-NEW"));
    assert(log->toPlainText().contains("SECOND-VISIBLE"));
    assert(count->text().contains("1 / 1"));
    QObject::disconnect(connection);
    clear->click();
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
    // With retained entries but no filter matches, export must not
    // replace the last successful file or create a new empty log.
    file.close();
    textFilter->setText(QStringLiteral("NO-SYNTHETIC-MATCH"));
    // Five messages received, three retained, none matching both filters.
    assert(tab.getMessageCount() == 5 && count->text().contains("0 / 3"));
    assert(!exportButton->isEnabled());
    assert(!tab.exportLogsToFile(path));
    const auto newPath = directory.filePath(QStringLiteral("no-visible.txt"));
    assert(!tab.exportLogsToFile(newPath) && !QFile::exists(newPath));
    assert(file.open(QIODevice::ReadOnly));
    assert(file.readAll() == contents);
    file.close();
    textFilter->clear();
    assert(exportButton->isEnabled());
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
    // The preference survives creation of a fresh card; temporary filters
    // must not follow it or hide the first entries of the new view.
    {
        filter->setCurrentIndex(filter->findData("ERROR"));
        textFilter->setText(QStringLiteral("synthetic-query"));
        ::tab::DebugTab reopened;
        auto* reopenedScroll = reopened.findChild<QCheckBox*>("diagnosticAutoScroll");
        auto* reopenedFilter = reopened.findChild<QComboBox*>("diagnosticFilter");
        auto* reopenedText = reopened.findChild<QLineEdit*>("diagnosticTextFilter");
        auto* reopenedLog = reopened.findChild<QTextEdit*>("diagnosticLog");
        assert(reopenedScroll && reopenedFilter && reopenedText && reopenedLog);
        assert(reopenedScroll->isChecked());
        assert(reopenedFilter->currentData().toString() == QStringLiteral("ALL"));
        assert(reopenedText->text().isEmpty());
        reopened.addDebugMessage(QStringLiteral("FRESH-INFO"), QStringLiteral("INFO"));
        reopened.addDebugMessage(QStringLiteral("FRESH-ERROR"), QStringLiteral("ERROR"));
        assert(reopenedLog->toPlainText().contains(QStringLiteral("FRESH-INFO")));
        assert(reopenedLog->toPlainText().contains(QStringLiteral("FRESH-ERROR")));
        textFilter->clear();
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

    // A worker burst must not create one Qt MetaCall per message. All
    // retained messages and notifications still arrive in FIFO order.
    class DrainCounter final : public QObject {
    public:
        int calls{0};
        bool eventFilter(QObject* object, QEvent* event) override
        {
            if (event->type() == QEvent::MetaCall) ++calls;
            return QObject::eventFilter(object, event);
        }
    } drains;
    tab.installEventFilter(&drains);
    tab.setMaxLines(400);
    QStringList delivered;
    const auto messageConnection = QObject::connect(&tab, &tab::DebugTab::debugMessageAdded,
        &tab, [&](const QString& message) { delivered.append(message); });
    std::thread burst([&tab] {
        for (int i = 0; i < 300; ++i)
            tab.addDebugMessage(QStringLiteral("ASYNC-BURST-%1").arg(i), "INFO");
    });
    burst.join();
    assert(tab.getMessageCount() == 0);
    for (int i = 0; i < 5; ++i)
        QCoreApplication::sendPostedEvents(&tab, QEvent::MetaCall);
    assert(drains.calls == 3);
    assert(tab.getMessageCount() == 300 && delivered.size() == 300);
    assert(log->document()->blockCount() == 300);
    for (int i = 0; i < 300; ++i)
        assert(delivered.at(i) == QStringLiteral("ASYNC-BURST-%1").arg(i));
    QObject::disconnect(messageConnection);
    tab.removeEventFilter(&drains);
    clear->click();

    // Clear discards queued messages admitted before the operator action.
    tab.addDebugMessage("OLD-VISIBLE", "INFO");
    std::thread pendingBeforeClear([&] { tab.addDebugMessage("OLD-PENDING", "INFO"); });
    pendingBeforeClear.join();
    assert(clear->isEnabled());
    clear->click();
    std::thread freshAfterClear([&] { tab.addDebugMessage("NEW-PENDING", "INFO"); });
    freshAfterClear.join();
    for (int i = 0; i < 3; ++i)
        QCoreApplication::sendPostedEvents(&tab, QEvent::MetaCall);
    assert(tab.getMessageCount() == 1);
    assert(log->toPlainText().contains("NEW-PENDING"));
    assert(!log->toPlainText().contains("OLD-PENDING") && !log->toPlainText().contains("OLD-VISIBLE"));
    clear->click();

    // A direct notification may clear a batch while the drain is running.
    const auto reentrantClear = QObject::connect(&tab, &tab::DebugTab::debugMessageAdded,
        &tab, [&](const QString& message) {
            if (message == "CLEAR-DURING-DRAIN") {
                tab.clearTerminal();
                std::thread fresh([&] { tab.addDebugMessage("FRESH-AFTER-DRAIN-CLEAR", "INFO"); });
                fresh.join();
            }
        });
    std::thread reentrantProducer([&] {
        tab.addDebugMessage("CLEAR-DURING-DRAIN", "INFO");
        tab.addDebugMessage("RETIRED-DRAIN-TAIL", "INFO");
    });
    reentrantProducer.join();
    for (int i = 0; i < 3; ++i)
        QCoreApplication::sendPostedEvents(&tab, QEvent::MetaCall);
    assert(tab.getMessageCount() == 1);
    assert(log->toPlainText().contains("FRESH-AFTER-DRAIN-CLEAR"));
    assert(!log->toPlainText().contains("RETIRED-DRAIN-TAIL"));
    QObject::disconnect(reentrantClear);
    clear->click();

    // A filter rebuild should group the visible insertions into a single
    // edit block, without changing retained history or producing log events.
    tab.setMaxLines(128);
    for (int i = 0; i < 128; ++i)
        tab.addDebugMessage(QStringLiteral("BATCH-%1 <literal>").arg(i),
                            i % 2 == 0 ? "INFO" : "ERROR");
    const auto fullLog = log->toPlainText();
    int rebuildChanges = 0;
    const auto rebuildConnection = QObject::connect(log->document(),
        &QTextDocument::contentsChanged, &tab, [&] { ++rebuildChanges; });
    filter->setCurrentIndex(filter->findData("ERROR"));
    assert(rebuildChanges <= 2); // clear + grouped insertion
    assert(log->document()->blockCount() == 64);
    assert(count->text().contains("64 / 128"));
    assert(tab.getMessageCount() == 128);
    assert(log->toPlainText().contains("BATCH-127 <literal>"));
    assert(!log->toPlainText().contains("BATCH-126 <literal>"));
    rebuildChanges = 0;
    filter->setCurrentIndex(filter->findData("ALL"));
    assert(rebuildChanges <= 2);
    assert(log->toPlainText() == fullLog);
    assert(log->document()->blockCount() == 128);
    assert(count->text().contains("128 / 128"));
    assert(tab.getMessageCount() == 128);
    QObject::disconnect(rebuildConnection);
    clear->click();

    auto* sampleTimer = tab.findChild<QTimer*>("diagnosticSensorUiTimer");
    auto* lastData = tab.findChild<QLabel*>("diagnosticLastDataTime");
    assert(sampleTimer && lastData);
    QLabel* rawValue = nullptr;
    QLabel* calibratedValue = nullptr;
    for (auto* label : tab.findChildren<QLabel*>()) {
        if (label->text().startsWith(QStringLiteral("Wartość surowa:"))) {
            assert(!rawValue);
            rawValue = label;
        }
        if (label->text().startsWith(QStringLiteral("Wartość skalibrowana:"))) {
            assert(!calibratedValue);
            calibratedValue = label;
        }
    }
    assert(rawValue && calibratedValue);
    const auto rawDescription = rawValue->accessibleDescription();
    const auto calibratedDescription = calibratedValue->accessibleDescription();
    assert(!rawDescription.isEmpty() && !calibratedDescription.isEmpty());
    assert(rawDescription != calibratedDescription);
    const auto checkDescriptions = [&] {
        assert(rawValue->accessibleDescription() == rawDescription);
        assert(rawValue->toolTip() == rawDescription);
        assert(calibratedValue->accessibleDescription() == calibratedDescription);
        assert(calibratedValue->toolTip() == calibratedDescription);
    };
    checkDescriptions();
    // Diagnostic snapshots should remain readable on narrow displays.
    for (const auto* name : {"diagnosticPortName", "diagnosticBaudRate",
                            "diagnosticLastDataTime", "diagnosticRawValue",
                            "diagnosticCalibratedValue"}) {
        const auto* label = tab.findChild<QLabel*>(name);
        assert(label && label->wordWrap());
        assert(label->textFormat() == Qt::PlainText);
    }
    const auto* portLabel = tab.findChild<QLabel*>("diagnosticPortName");
    const auto* baudLabel = tab.findChild<QLabel*>("diagnosticBaudRate");
    assert(baudLabel);
    const auto baudDescription = baudLabel->accessibleDescription();
    assert(baudDescription.contains(QStringLiteral("bodach")));
    assert(baudDescription.contains(QStringLiteral("nie częstotliwość próbkowania")));
    assert(baudLabel->toolTip() == baudDescription);
    assert(portLabel->text() == QStringLiteral("Port: ---"));
    assert(baudLabel->text() == QStringLiteral("Szybkość portu: ---"));
    assert(!sampleTimer->isActive());
    tab.show();
    assert(sampleTimer->isActive());
    sensor::SensorData sample;
    sample.isValid = true;
    sample.value = 42;
    tab.onConnectionStatusChanged(true, QStringLiteral("synthetic connection"));
    tab.onSensorDataReceived(sample);
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    checkDescriptions();
    const auto receivedTimestamp = lastData->text();
    assert(!receivedTimestamp.contains("---"));
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(lastData->text() == receivedTimestamp); // no new frame, no fake new receipt time
    tab.onSensorDataReceived(sample); // pending snapshot from old connection
    tab.onConnectionStatusChanged(false, QStringLiteral("synthetic disconnect"));
    assert(portLabel->text() == QStringLiteral("Port: ---"));
    assert(baudLabel->text() == QStringLiteral("Szybkość portu: ---"));
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(lastData->text().contains("---"));
    checkDescriptions();
    tab.onConnectionStatusChanged(true, QStringLiteral("synthetic reconnect"));
    assert(lastData->text().contains("---"));
    tab.onSensorDataReceived(sample);
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(!lastData->text().contains("---"));

    tab.hide();
    assert(!sampleTimer->isActive());
    tab.onConnectionStatusChanged(false, QStringLiteral("hidden disconnect"));
    tab.onConnectionStatusChanged(true, QStringLiteral("hidden reconnect"));
    std::thread sensorProducer([&tab, &sample]() { tab.onSensorDataReceived(sample); });
    sensorProducer.join();
    assert(!sampleTimer->isActive());
    assert(lastData->text().contains("---"));
    tab.show();
    assert(sampleTimer->isActive());
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(!lastData->text().contains("---"));
    tab.hide();
    assert(!sampleTimer->isActive());

    // Replacing a service must clear both displayed and pending data.
    // These serial objects remain disconnected; no physical port is used.
    auto first = std::make_shared<sensor::SerialCommunication>();
    auto second = std::make_shared<sensor::SerialCommunication>();
    tab.setSerialConnection(first);
    tab.onConnectionStatusChanged(true, QStringLiteral("fixture connection"));
    tab.onSensorDataReceived(sample);
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(tab.isArduinoConnected() && !lastData->text().contains("---"));
    const QString firstReceipt = lastData->text();
    tab.setSerialConnection(first);
    assert(tab.isArduinoConnected() && lastData->text() == firstReceipt);
    tab.onSensorDataReceived(sample);
    tab.setSerialConnection(second);
    assert(!tab.isArduinoConnected() && lastData->text().contains("---"));
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(lastData->text().contains("---"));

    tab.onConnectionStatusChanged(true, QStringLiteral("second fixture connection"));
    tab.onSensorDataReceived(sample);
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(!lastData->text().contains("---"));
    tab.onSensorDataReceived(sample);
    tab.setSerialConnection(nullptr);
    assert(!tab.isArduinoConnected() && lastData->text().contains("---"));
    assert(QMetaObject::invokeMethod(sampleTimer, "timeout", Qt::DirectConnection));
    assert(lastData->text().contains("---"));

    // The exported human-readable text is portable across system locales.
    filter->setCurrentIndex(filter->findData("ALL"));
    clear->click();
    const QString unicodeMessage = QStringLiteral("Fikcyjna próba: żółć i łąka");
    tab.addDebugMessage(unicodeMessage, QStringLiteral("INFO"));
    const QString utf8Path = directory.filePath(QStringLiteral("diagnostic-utf8.txt"));
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    auto* previousCodec = QTextCodec::codecForLocale();
    auto* testCodec = QTextCodec::codecForName("ISO-8859-1");
    assert(testCodec);
    QTextCodec::setCodecForLocale(testCodec);
#endif
    const bool exported = tab.exportLogsToFile(utf8Path);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QTextCodec::setCodecForLocale(previousCodec);
#endif
    assert(exported);
    QFile utf8File(utf8Path);
    assert(utf8File.open(QIODevice::ReadOnly));
    assert(utf8File.readAll().contains(unicodeMessage.toUtf8()));

}
