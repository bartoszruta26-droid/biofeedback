#include "tab/PatientTab.hpp"
#include <QApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QMenu>
#include <QItemSelectionModel>
#include <QAbstractItemModel>
#include <QTimer>
#include <QMessageBox>
#include <QShortcut>
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>

int main(int argc, char** argv)
{
    QTemporaryDir storage;
    assert(storage.isValid());
    qputenv("XDG_DATA_HOME", storage.path().toUtf8());
    QApplication app(argc, argv);
    tab::PatientTab card;
    auto* table = card.findChild<QTableWidget*>("patientTable");
    auto* id = card.findChild<QLineEdit*>("patientIdentifier");
    auto* first = card.findChild<QLineEdit*>("patientFirstName");
    auto* notes = card.findChild<QTextEdit*>("patientNotes");
    auto* save = card.findChild<QPushButton*>("patientSave");
    auto* edit = card.findChild<QPushButton*>("patientEdit");
    auto* cancel = card.findChild<QPushButton*>("patientCancel");
    auto* remove = card.findChild<QPushButton*>("patientDelete");
    auto* icf = card.findChild<QToolButton*>("patientIcfMenu");
    auto* files = card.findChild<QToolButton*>("patientFileMenu");
    assert(table && id && first && notes && save && edit && cancel && remove && icf && files);
    assert(save->property("buttonRole").toString() == "primary");
    assert(edit->property("buttonRole").toString() == "secondary");
    assert(remove->property("buttonRole").toString() == "destructive");
    assert(cancel->property("buttonRole").toString() == "secondary");
    assert(icf->toolButtonStyle() == Qt::ToolButtonTextBesideIcon);
    assert(files->toolButtonStyle() == Qt::ToolButtonTextBesideIcon);
    assert(icf->menu()->actions().size() == 2 && files->menu()->actions().size() == 2);
    auto* exportAction = files->menu()->actions().at(1);
    assert(exportAction->objectName() == "patientExport" && !exportAction->isEnabled());
    assert(!edit->isEnabled() && !remove->isEnabled() && !icf->isEnabled());

    // Deliberately non-real identifiers in an isolated test fixture.
    const QString a = "test-a", b = "test-b";
    int added = 0, updated = 0, changed = 0;
    QString lastChanged;
    QObject::connect(&card, &tab::PatientTab::patientAdded, [&] { ++added; });
    QObject::connect(&card, &tab::PatientTab::patientUpdated, [&] { ++updated; });
    QObject::connect(&card, &tab::PatientTab::patientRecordChanged,
        [&](const QString& key) { ++changed; lastChanged = key; });
    table->sortItems(1, Qt::AscendingOrder);
    card.addPatient(a, "Zulu", "First", QDate(2000,1,1), "M", "Literal <b>note</b>");
    card.addPatient(b, "Alpha", "Second", QDate(2000,1,1), "K", "Other");
    assert(added == 2 && changed == 2 && card.patientCount() == 2 && exportAction->isEnabled());
    const QString csvPath = storage.filePath("synthetic-patients.csv");
    assert(card.exportToCSV(csvPath));
    const auto readExport = [&]() {
        QFile file(csvPath);
        assert(file.open(QIODevice::ReadOnly));
        return file.readAll();
    };
    const auto originalExport = readExport();
    assert(originalExport.startsWith("PESEL,Imie,Nazwisko,Data_Urodzenia,Plec,Uwagi"));
    assert(originalExport.contains("test-a,Zulu,First,2000-01-01,M"));
    assert(!card.exportToCSV(storage.filePath("missing-directory/patients.csv")));
    auto rowFor = [&](const QString& key) {
        for (int row = 0; row < table->rowCount(); ++row)
            if (table->item(row,0)->text() == key) return row;
        return -1;
    };
    assert(table->item(rowFor(a), 1)->text() == "Zulu");
    assert(table->item(rowFor(b), 2)->text() == "Second");
    // Explicit search keeps all records visible and does not change the archive.
    auto* search = card.findChild<QLineEdit*>("patientSearch");
    auto* findNext = card.findChild<QPushButton*>("patientFindNext");
    auto* searchStatus = card.findChild<QLabel*>("patientSearchStatus");
    auto* findPrevious = card.findChild<QPushButton*>("patientFindPrevious");
    assert(findPrevious && !findPrevious->isEnabled());
    auto* nextShortcut = search->findChild<QShortcut*>("patientSearchNextShortcut");
    auto* previousShortcut = search->findChild<QShortcut*>("patientSearchPreviousShortcut");
    auto* clearShortcut = search->findChild<QShortcut*>("patientSearchClearShortcut");
    assert(clearShortcut && clearShortcut->context() == Qt::WidgetShortcut);
    assert(clearShortcut->key() == QKeySequence(Qt::Key_Escape) && !clearShortcut->autoRepeat());
    assert(nextShortcut && previousShortcut);
    assert(nextShortcut->context() == Qt::WidgetShortcut && previousShortcut->context() == Qt::WidgetShortcut);
    assert(nextShortcut->key() == QKeySequence(Qt::Key_F3));
    assert(previousShortcut->key() == QKeySequence(Qt::SHIFT | Qt::Key_F3));
    assert(!nextShortcut->autoRepeat() && !previousShortcut->autoRepeat());
    assert(search && findNext && searchStatus && !findNext->isEnabled());
    search->setText("  zULu first  ");
    assert(findNext->isEnabled() && card.getCurrentPatientPesel().isEmpty());
    findNext->click();
    assert(card.getCurrentPatientPesel() == a);
    search->setText("TEST-B");
    assert(card.getCurrentPatientPesel() == a);
    findNext->click();
    assert(card.getCurrentPatientPesel() == b);
    search->setText("no-synthetic-match");
    findNext->click();
    assert(card.getCurrentPatientPesel() == b && !searchStatus->text().isEmpty());
    table->selectRow(rowFor(a));
    assert(card.getCurrentPatientPesel() == a && searchStatus->text().isEmpty());
    table->selectRow(rowFor(b));
    search->setText("test-");
    findNext->click();
    assert(card.getCurrentPatientPesel() == a);
    findNext->click();
    assert(card.getCurrentPatientPesel() == b);
    assert(findPrevious->isEnabled());
    findPrevious->click();
    assert(card.getCurrentPatientPesel() == a);
    findPrevious->click();
    assert(card.getCurrentPatientPesel() == b);
    assert(QMetaObject::invokeMethod(previousShortcut, "activated", Qt::DirectConnection));
    assert(card.getCurrentPatientPesel() == a);
    assert(QMetaObject::invokeMethod(nextShortcut, "activated", Qt::DirectConnection));
    assert(card.getCurrentPatientPesel() == b);
    table->clearSelection();
    findPrevious->click();
    assert(card.getCurrentPatientPesel() == table->item(table->rowCount() - 1, 0)->text());
    assert(card.patientCount() == 2 && !table->isRowHidden(rowFor(a)) &&
           !table->isRowHidden(rowFor(b)) && changed == 2);
    assert(card.exportToCSV(csvPath) && readExport() == originalExport);
    const QString selectedBeforeClear = card.getCurrentPatientPesel();
    assert(QMetaObject::invokeMethod(clearShortcut, "activated", Qt::DirectConnection));
    assert(search->text().isEmpty() && card.getCurrentPatientPesel() == selectedBeforeClear);
    assert(!findNext->isEnabled() && !findPrevious->isEnabled() && searchStatus->text().isEmpty());
    table->clearSelection();

    // A direct patientSelected receiver can redirect or clear the selection.
    // The superseded selection must not publish a second context notification.
    QStringList contexts;
    const auto contextConnection = QObject::connect(&card, &tab::PatientTab::currentPatientChanged,
        &card, [&](const QString& key, const QString&) { contexts.append(key); });
    bool redirect = true;
    const auto redirectConnection = QObject::connect(&card, &tab::PatientTab::patientSelected,
        &card, [&](const QString& key, const QString&, const QString&) {
            if (redirect && key == a) {
                redirect = false;
                table->selectRow(rowFor(b));
            }
        });
    table->selectRow(rowFor(a));
    assert(card.getCurrentPatientPesel() == b);
    assert(contexts == QStringList{b});
    QObject::disconnect(redirectConnection);
    contexts.clear();
    const auto clearConnection = QObject::connect(&card, &tab::PatientTab::patientSelected,
        &card, [&](const QString& key, const QString&, const QString&) {
            if (key == a) table->clearSelection();
        });
    table->selectRow(rowFor(a));
    assert(card.getCurrentPatientPesel().isEmpty());
    assert(contexts == QStringList{QString()});
    QObject::disconnect(clearConnection);
    QObject::disconnect(contextConnection);
    table->selectRow(rowFor(a));
    assert(card.getCurrentPatientPesel() == a && edit->isEnabled() && icf->isEnabled());
    // Invalid/stale double-click coordinates must not edit another patient.
    for (const int row : {-1, table->rowCount(), table->rowCount() + 1}) {
        assert(QMetaObject::invokeMethod(&card, "onTableRowDoubleClicked",
            Qt::DirectConnection, Q_ARG(int, row), Q_ARG(int, 0)));
        assert(!id->isReadOnly() && table->isEnabled());
        assert(card.getCurrentPatientPesel() == a);
    }
    for (const int column : {-1, table->columnCount()}) {
        assert(QMetaObject::invokeMethod(&card, "onTableRowDoubleClicked",
            Qt::DirectConnection, Q_ARG(int, rowFor(b)), Q_ARG(int, column)));
        assert(!id->isReadOnly() && table->isEnabled());
        assert(card.getCurrentPatientPesel() == a);
    }
    assert(QMetaObject::invokeMethod(&card, "onTableRowDoubleClicked",
        Qt::DirectConnection, Q_ARG(int, rowFor(a)), Q_ARG(int, 1)));
    assert(id->isReadOnly() && id->text() == a && !table->isEnabled());
    cancel->click();
    edit->click();
    assert(id->isReadOnly() && id->text() == a && !table->isEnabled());
    assert(!remove->isEnabled() && !icf->isEnabled() && !files->isEnabled());
    assert(!search->isEnabled() && !findNext->isEnabled() && !findPrevious->isEnabled());
    assert(notes->toPlainText() == "Literal <b>note</b>");
    first->setText("Aardvark");
    assert(!card.exportToCSV(csvPath)); // no export while editing
    assert(readExport() == originalExport);
    save->click();
    assert(updated == 1 && added == 2 && changed == 3 && lastChanged == a);
    assert(card.patientCount() == 2 && table->item(rowFor(a), 1)->text() == "Aardvark");
    assert(table->item(rowFor(b), 1)->text() == "Alpha");
    assert(card.exportToCSV(csvPath)); // replace only after a successful write
    assert(readExport().contains("test-a,Aardvark,First,2000-01-01,M"));
    assert(!id->isReadOnly() && table->isEnabled() && files->isEnabled());
    table->selectRow(rowFor(a));
    edit->click();
    first->setText("Discard");
    cancel->click();
    assert(updated == 1 && changed == 3 && table->item(rowFor(a), 1)->text() == "Aardvark");
    table->clearSelection();
    assert(!edit->isEnabled() && !remove->isEnabled() && !icf->isEnabled());
    assert(card.getCurrentPatientPesel().isEmpty());

    QStringList deleted;
    QObject::connect(&card, &tab::PatientTab::patientRecordDeleted,
                     [&](const QString& key) { deleted.append(key); });
    auto respond = [&](QMessageBox::StandardButton answer, bool changeSelection) {
        QTimer::singleShot(0, &card, [&, answer, changeSelection]() {
            auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            assert(dialog && dialog->objectName() == "destructiveConfirmation");
            assert(dialog->defaultButton() == dialog->button(QMessageBox::No));
            assert(dialog->escapeButton() == dialog->button(QMessageBox::No));
            assert(dialog->textFormat() == Qt::PlainText);
            if (changeSelection) table->selectRow(rowFor(b));
            dialog->button(answer)->click();
        });
    };
    table->selectRow(rowFor(a));
    respond(QMessageBox::No, false);
    remove->click();
    assert(deleted.isEmpty() && card.patientCount() == 2);
    respond(QMessageBox::No, false);
    card.clearAllPatients();
    assert(deleted.isEmpty() && card.patientCount() == 2);
    respond(QMessageBox::Yes, true);
    remove->click(); // selected identity changed during the dialog
    assert(deleted.isEmpty() && card.patientCount() == 2);
    table->selectRow(rowFor(a));
    respond(QMessageBox::Yes, false);
    remove->click();
    assert(deleted == QStringList({a}) && card.patientCount() == 1 && rowFor(b) >= 0);

    // Round-trip all six fields, including multiline and quoted notes.
    const QString roundTripPath = storage.filePath("round-trip.csv");
    const QString multiline = QStringLiteral("Zażółć, \"cytat\"\nDruga linia");
    tab::PatientTab source;
    source.addPatient("fixture-c", "A, B", "Quoted \"name\"", QDate(2001,2,3), "K", multiline);
    source.addPatient("fixture-d", "Empty", "Note", QDate(2002,3,4), "M", QStringLiteral(""));
    assert(source.exportToCSV(roundTripPath));
    tab::PatientTab destination;
    auto* destNotes = destination.findChild<QTextEdit*>("patientNotes");
    auto* destTable = destination.findChild<QTableWidget*>("patientTable");
    assert(destNotes && destTable);
    destNotes->setPlainText("unrelated form text");
    int imported = 0;
    QObject::connect(&destination, &tab::PatientTab::patientRecordChanged, [&] { ++imported; });
    assert(destination.importFromCSV(roundTripPath));
    assert(destination.patientCount() == 2 && imported == 2);
    for (int row = 0; row < destTable->rowCount(); ++row) {
        const auto key = destTable->item(row, 0)->text();
        if (key == "fixture-c") {
            assert(destTable->item(row, 1)->text() == "A, B");
            assert(destTable->item(row, 2)->text() == "Quoted \"name\"");
            assert(destTable->item(row, 5)->text() == multiline);
        } else {
            assert(key == "fixture-d" && destTable->item(row, 5)->text().isEmpty());
        }
    }
    assert(!destination.importFromCSV(roundTripPath)); // duplicate identities
    assert(destination.patientCount() == 2 && imported == 2);
    const auto reject = [&](const QByteArray& payload) {
        const QString malformed = storage.filePath("malformed.csv");
        QFile f(malformed);
        assert(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        assert(f.write(payload) == payload.size());
        f.close();
        assert(!destination.importFromCSV(malformed));
        assert(destination.patientCount() == 2 && imported == 2);
    };
    const QByteArray header = "PESEL,Imie,Nazwisko,Data_Urodzenia,Plec,Uwagi\r\n";
    const QByteArray validRow = "fixture-e,First,Last,2000-01-01,M,\r\n";
    reject(header + validRow + "fixture-f,First,Last,2000-01-01,M,\"unterminated");
    reject(header + validRow + validRow);
    reject(header + validRow + "fixture-f,First,Last,invalid-date,M,\r\n");
    reject(header + validRow + "fixture-c,First,Last,2000-01-01,M,\r\n");
    reject(header + validRow + "fixture-f,First,Last,2000-01-01,M,\"closed\"junk\r\n");
    reject(header + validRow + QByteArray("fixture-f,First,Last,2000-01-01,M,") + QByteArray(1, char(0xff)));
    reject(header + validRow + " fixture-c ,First,Last,2000-01-01,M,\r\n");

    // A valid mixed import with a legacy five-field header and UTF-8 BOM.
    // The existing records remain unchanged and new notes stay empty.
    const QString legacyPath = storage.filePath("legacy.csv");
    {
        QFile f(legacyPath);
        assert(f.open(QIODevice::WriteOnly));
        const QByteArray payload = QByteArray::fromHex("efbbbf") +
            "PESEL,Imie,Nazwisko,Data_Urodzenia,Plec\r\n"
            "fixture-e,First,Last,2000-01-01,M\r\n"
            "fixture-f,Another,Patient,,K";
        assert(f.write(payload) == payload.size());
    }
    assert(destination.importFromCSV(legacyPath));
    assert(destination.patientCount() == 4 && imported == 4);
    for (int row = 0; row < destTable->rowCount(); ++row) {
        const auto key = destTable->item(row, 0)->text();
        if (key == "fixture-c")
            assert(destTable->item(row, 5)->text() == multiline);
        else
            assert(destTable->item(row, 5)->text().isEmpty());
    }
    assert(!destination.importFromCSV(legacyPath));
    assert(destination.patientCount() == 4 && imported == 4);

    const QString batchPath = storage.filePath("batch.csv");
    {
        QFile f(batchPath);
        assert(f.open(QIODevice::WriteOnly));
        QByteArray payload = header;
        for (int i = 0; i < 32; ++i) {
            payload += "batch-" + QByteArray::number(i) + ",Batch-" +
                QByteArray::number(i).rightJustified(2, '0') + ",Synthetic,2000-01-01,M,\r\n";
        }
        assert(f.write(payload) == payload.size());
    }
    destTable->sortItems(1, Qt::DescendingOrder);
    for (int row = 0; row < destTable->rowCount(); ++row) {
        if (destTable->item(row, 0)->text() == "fixture-c")
            destTable->selectRow(row);
    }
    assert(destination.getCurrentPatientPesel() == "fixture-c");
    int layouts = 0;
    const auto layoutConnection = QObject::connect(destTable->model(),
        &QAbstractItemModel::layoutChanged, &destination, [&] { ++layouts; });
    assert(destination.importFromCSV(batchPath));
    assert(destination.patientCount() == 36 && imported == 36);
    assert(destTable->isSortingEnabled() && destTable->updatesEnabled());
    assert(layouts <= 1);
    assert(destination.getCurrentPatientPesel() == "fixture-c");
    assert(destTable->selectionModel()->selectedRows().size() == 1);
    assert(destTable->item(destTable->selectionModel()->selectedRows().first().row(), 0)->text() == "fixture-c");
    for (int row = 1; row < destTable->rowCount(); ++row)
        assert(destTable->item(row - 1, 1)->text().localeAwareCompare(destTable->item(row, 1)->text()) >= 0);
    QObject::disconnect(layoutConnection);

    // Editing an imported record without a date must preserve the absence
    // of that date unless the operator explicitly supplies it.
    auto* unknown = destination.findChild<QCheckBox*>("patientBirthDateUnknown");
    auto* birth = destination.findChild<QDateEdit*>("patientBirthDate");
    auto* destSave = destination.findChild<QPushButton*>("patientSave");
    auto* destFirst = destination.findChild<QLineEdit*>("patientFirstName");
    auto* destEdit = destination.findChild<QPushButton*>("patientEdit");
    assert(unknown && birth && destSave && destFirst && destEdit);
    const auto selectFixture = [&] {
        for (int row = 0; row < destTable->rowCount(); ++row)
            if (destTable->item(row, 0)->text() == "fixture-f") {
                destTable->selectRow(row);
                return;
            }
        assert(false);
    };
    QDate persistedDate;
    int fixtureEdits = 0;
    QObject::connect(&destination, &tab::PatientTab::patientRecordChanged,
        [&](const QString& key, const QString&, const QString&, const QDate& date) {
            if (key == "fixture-f") { persistedDate = date; ++fixtureEdits; }
        });
    selectFixture();
    destEdit->click();
    assert(unknown->isChecked() && !birth->isEnabled());
    destFirst->setText("Edited");
    destSave->click();
    assert(fixtureEdits == 1 && !persistedDate.isValid());
    selectFixture();
    destEdit->click();
    assert(unknown->isChecked() && !birth->isEnabled());
    unknown->setChecked(false);
    assert(birth->isEnabled());
    birth->setDate(QDate(2000, 2, 29));
    destSave->click();
    assert(fixtureEdits == 2 && persistedDate == QDate(2000, 2, 29));

    // Editing a historical record with an absent gender must preserve the
    // stored value, not silently take the new-form default.
    destination.addPatient("fixture-unknown-gender", "Synthetic", "Record", QDate(), QStringLiteral(""), QStringLiteral(""));
    QString savedGender = QStringLiteral("not-saved");
    QObject::connect(&destination, &tab::PatientTab::patientRecordChanged,
        [&](const QString& key, const QString&, const QString&, const QDate&, const QString& gender, const QString&) {
            if (key == "fixture-unknown-gender") savedGender = gender;
        });
    for (int row = 0; row < destTable->rowCount(); ++row) {
        if (destTable->item(row, 0)->text() == "fixture-unknown-gender") {
            destTable->selectRow(row);
            break;
        }
    }
    assert(destination.getCurrentPatientPesel() == "fixture-unknown-gender");
    destEdit->click();
    assert(destination.findChild<QLineEdit*>("patientIdentifier")->text() == "fixture-unknown-gender");
    destFirst->setText("Edited");
    destSave->click();
    assert(savedGender.isEmpty());
    auto* destGender = destination.findChild<QComboBox*>("patientGender");
    auto* destIdentifier = destination.findChild<QLineEdit*>("patientIdentifier");
    assert(destGender && destIdentifier && destIdentifier->maxLength() == 11);
    destination.addPatient("fixture-legacy-gender", "Synthetic", "Legacy", QDate(), "legacy-code", QStringLiteral(""));
    QString savedLegacyGender;
    int legacyEdits = 0;
    QObject::connect(&destination, &tab::PatientTab::patientRecordChanged,
        [&](const QString& key, const QString&, const QString&, const QDate&, const QString& gender, const QString&) {
            if (key == "fixture-legacy-gender") { savedLegacyGender = gender; ++legacyEdits; }
        });
    const auto selectLegacyGender = [&] {
        for (int row = 0; row < destTable->rowCount(); ++row)
            if (destTable->item(row, 0)->text() == "fixture-legacy-gender") {
                destTable->selectRow(row); return;
            }
        assert(false);
    };
    selectLegacyGender();
    destEdit->click();
    assert(destIdentifier->text() == "fixture-legacy-gender" && destIdentifier->isReadOnly());
    assert(destGender->currentData().toString() == "legacy-code");
    destSave->click();
    assert(legacyEdits == 1 && savedLegacyGender == "legacy-code");
    assert(destGender->findData("legacy-code") < 0 && destIdentifier->maxLength() == 11);
    selectLegacyGender();
    destEdit->click();
    destGender->setCurrentIndex(destGender->findData("K"));
    destSave->click();
    assert(legacyEdits == 2 && savedLegacyGender == "K");

    // Import must also preserve an explicitly disabled sort/update state.
    tab::PatientTab unsorted;
    auto* unsortedTable = unsorted.findChild<QTableWidget*>("patientTable");
    assert(unsortedTable);
    unsortedTable->setSortingEnabled(false);
    unsortedTable->setUpdatesEnabled(false);
    assert(unsorted.importFromCSV(batchPath));
    assert(!unsortedTable->isSortingEnabled() && !unsortedTable->updatesEnabled());
    assert(unsorted.patientCount() == 32);
    assert(unsortedTable->item(0, 0)->text() == "batch-0");
    assert(unsortedTable->item(31, 0)->text() == "batch-31");

    // Polish keyboard accents and decomposed Unicode affect search only.
    tab::PatientTab accents;
    accents.addPatient("fixture-accent-a", QStringLiteral("Łucja"), QStringLiteral("Żółć"),
                       QDate(2000, 1, 1), "K", QStringLiteral(""));
    accents.addPatient("fixture-accent-b", "Anna", "Test",
                       QDate(2000, 1, 1), "K", QStringLiteral(""));
    auto* accentTable = accents.findChild<QTableWidget*>("patientTable");
    auto* accentSearch = accents.findChild<QLineEdit*>("patientSearch");
    auto* accentNext = accents.findChild<QPushButton*>("patientFindNext");
    auto* accentPrevious = accents.findChild<QPushButton*>("patientFindPrevious");
    assert(accentTable && accentSearch && accentNext && accentPrevious);
    const auto selectAccent = [&](const QString& query, QPushButton* button) {
        accentTable->clearSelection();
        accentSearch->setText(query);
        assert(button->isEnabled());
        button->click();
        assert(accents.getCurrentPatientPesel() == "fixture-accent-a");
        const int row = accentTable->currentRow();
        assert(row >= 0);
        assert(accentTable->item(row, 1)->text() == QStringLiteral("Łucja"));
        assert(accentTable->item(row, 2)->text() == QStringLiteral("Żółć"));
    };
    selectAccent(QStringLiteral("  LUCJA zolc  "), accentNext);
    selectAccent(QStringLiteral("ŁUCJA ŻÓŁĆ"), accentPrevious);
    selectAccent(QStringLiteral("Łucja Żółć").normalized(QString::NormalizationForm_D), accentNext);
    accentSearch->setText(QStringLiteral("no-synthetic-match"));
    accentNext->click();
    assert(accents.getCurrentPatientPesel() == "fixture-accent-a");
    assert(accents.patientCount() == 2);
    for (int row = 0; row < accentTable->rowCount(); ++row) assert(!accentTable->isRowHidden(row));
    accentSearch->setText(QString(QChar(0x0301)));
    assert(!accentNext->isEnabled() && !accentPrevious->isEnabled());


}
