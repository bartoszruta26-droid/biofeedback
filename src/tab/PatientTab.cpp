#include "tab/PatientTab.hpp"
#include "gui/NavigationStyle.hpp"
#include "gui/ConfirmationDialog.hpp"
#include <QScopedValueRollback>
#include "core/RuntimePaths.hpp"
#include <QFileInfo>
#include <QSaveFile>
#include <QTextCodec>
#include <QSet>
#include <QVector>
#include <QTextStream>
#include <QDateTime>
#include <QUuid>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QShortcut>
#include <QSignalBlocker>
#include <QItemSelectionModel>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>

namespace {

constexpr int MaximumPatientCsvBytes = 16 * 1024 * 1024;
constexpr int MaximumPatientCsvRows = 100000;

// Normalize only the lookup key: stored identifiers and chart labels stay intact.
QString patientSearchKey(const QString& value)
{
    const QString normalized = value.toCaseFolded().normalized(QString::NormalizationForm_D);
    QString key;
    key.reserve(normalized.size());
    for (const QChar ch : normalized) {
        const auto category = ch.category();
        if (category == QChar::Mark_NonSpacing || category == QChar::Mark_SpacingCombining ||
            category == QChar::Mark_Enclosing) continue;
        key.append(ch == QChar(0x0142) ? QChar(QLatin1Char('l')) : ch);
    }
    return key;
}

QString csvField(QString field)
{
    if (!field.contains(',') && !field.contains('"') &&
        !field.contains('\n') && !field.contains('\r')) return field;
    field.replace(QStringLiteral("\""), QStringLiteral("\"\""));
    return QStringLiteral("\"") + field + QStringLiteral("\"");
}

// Strict CSV state machine: escaped quotes and embedded line breaks belong
// to the same field. Reject malformed records instead of partially importing.
bool parsePatientCsv(QString text, QVector<QStringList>& rows)
{
    if (text.startsWith(QChar(0xfeff))) text.remove(0, 1);
    enum class State { Start, Bare, Quoted, Closed };
    State state = State::Start;
    QString field = QStringLiteral("");
    QStringList row;
    const auto finishField = [&]() {
        row.append(field);
        field = QStringLiteral("");
        state = State::Start;
        return row.size() <= 6;
    };
    const auto finishRow = [&]() {
        if (!finishField()) return false;
        if (!(row.size() == 1 && row.first().isEmpty())) {
            if (rows.size() >= MaximumPatientCsvRows + 1) return false;
            rows.append(row);
        }
        row.clear();
        return true;
    };
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (state == State::Quoted) {
            if (ch == '"') {
                if (i + 1 < text.size() && text.at(i + 1) == '"') {
                    field.append('"');
                    ++i;
                } else state = State::Closed;
            } else field.append(ch);
            continue;
        }
        if (ch == ',') {
            if (!finishField()) return false;
        } else if (ch == '\r' || ch == '\n') {
            if (ch == '\r' && i + 1 < text.size() && text.at(i + 1) == '\n') ++i;
            if (!finishRow()) return false;
        } else if (state == State::Closed) {
            return false;
        } else if (ch == '"') {
            if (state != State::Start) return false;
            state = State::Quoted;
        } else {
            field.append(ch);
            state = State::Bare;
        }
    }
    if (state == State::Quoted) return false;
    if (state != State::Start || !row.isEmpty() || !field.isEmpty()) {
        if (!finishRow()) return false;
    }
    return !rows.isEmpty();
}

} // namespace

namespace tab {

PatientTab::PatientTab(QWidget *parent)
    : QWidget(parent)
    , m_centralWidget(nullptr)
    , m_mainLayout(nullptr)
    , m_formGroup(nullptr)
    , m_formLayout(nullptr)
    , m_peselEdit(nullptr)
    , m_firstNameEdit(nullptr)
    , m_lastNameEdit(nullptr)
    , m_birthDateEdit(nullptr)
    , m_genderCombo(nullptr)
    , m_notesEdit(nullptr)
    , m_formButtonsLayout(nullptr)
    , m_addButton(nullptr)
    , m_editButton(nullptr)
    , m_deleteButton(nullptr)
    , m_clearButton(nullptr)
    , m_icfMenuButton(nullptr)
    , m_tableGroup(nullptr)
    , m_patientTable(nullptr)
    , m_actionButtonsLayout(nullptr)
    , m_fileMenuButton(nullptr)
    , m_exportAction(nullptr)
    , m_isEditMode(false)
    , m_currentPatientPesel("")
    , m_currentPatientDataPath("")
{
    setupUI();
    createConnections();
    updateActionAvailability();
}

PatientTab::~PatientTab()
{
    // Qt automatycznie czyści widgety z parentem
}

void PatientTab::setupUI()
{
    m_mainLayout = new QVBoxLayout(this);
    m_mainLayout->setSpacing(15);
    m_mainLayout->setContentsMargins(15, 15, 15, 15);

    setupPatientForm();
    setupPatientTable();
    setupButtons();
}

void PatientTab::setupPatientForm()
{
    m_formGroup = new QGroupBox(tr("Dane Pacjenta"), this);
    m_formGroup->setFont(QFont("Arial", 8, QFont::Bold));
    m_formLayout = new QFormLayout();
    m_formLayout->setSpacing(12);
    m_formLayout->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    // Pola formularza
    m_peselEdit = new QLineEdit(this);
    m_peselEdit->setObjectName(QStringLiteral("patientIdentifier"));
    m_peselEdit->setMaxLength(11);
    m_peselEdit->setPlaceholderText(tr("11 cyfr"));
    m_peselEdit->setMinimumHeight(30);
    m_peselEdit->setFont(QFont("Arial", 7));
    
    m_firstNameEdit = new QLineEdit(this);
    m_firstNameEdit->setObjectName(QStringLiteral("patientFirstName"));
    m_firstNameEdit->setPlaceholderText(tr("Imię"));
    m_firstNameEdit->setMinimumHeight(30);
    m_firstNameEdit->setFont(QFont("Arial", 7));
    
    m_lastNameEdit = new QLineEdit(this);
    m_lastNameEdit->setObjectName(QStringLiteral("patientLastName"));
    m_lastNameEdit->setPlaceholderText(tr("Nazwisko"));
    m_lastNameEdit->setMinimumHeight(30);
    m_lastNameEdit->setFont(QFont("Arial", 7));
    
    m_birthDateEdit = new QDateEdit(this);
    m_birthDateEdit->setCalendarPopup(true);
    m_birthDateEdit->setDisplayFormat("yyyy-MM-dd");
    m_birthDateEdit->setDate(QDate::currentDate().addYears(-18));
    m_birthDateEdit->setMinimumHeight(30);
    m_birthDateEdit->setFont(QFont("Arial", 7));
    m_birthDateEdit->setObjectName(QStringLiteral("patientBirthDate"));
    m_birthDateUnknown = new QCheckBox(tr("Nieznana data urodzenia"), this);
    m_birthDateUnknown->setObjectName(QStringLiteral("patientBirthDateUnknown"));
    m_birthDateUnknown->setToolTip(tr("Zapisz pustą datę, bez wprowadzania danych zastępczych"));
    connect(m_birthDateUnknown, &QCheckBox::toggled, this, [this](bool unknown) {
        m_birthDateEdit->setEnabled(!unknown);
    });
    
    m_genderCombo = new QComboBox(this);
    m_genderCombo->setObjectName(QStringLiteral("patientGender"));
    fillGenderCombo(m_genderCombo);
    m_genderCombo->setMinimumHeight(30);
    m_genderCombo->setFont(QFont("Arial", 7));
    
    m_notesEdit = new QTextEdit(this);
    m_notesEdit->setObjectName(QStringLiteral("patientNotes"));
    m_notesEdit->setMaximumHeight(80);
    m_notesEdit->setMinimumHeight(60);
    m_notesEdit->setPlaceholderText(tr("Dodatkowe uwagi (opcjonalne)"));
    m_notesEdit->setFont(QFont("Arial", 7));

    // Dodawanie pól do layoutu
    m_formLayout->addRow(tr("PESEL:"), m_peselEdit);
    m_formLayout->addRow(tr("Imię:"), m_firstNameEdit);
    m_formLayout->addRow(tr("Nazwisko:"), m_lastNameEdit);
    m_formLayout->addRow(tr("Data urodzenia:"), m_birthDateEdit);
    m_formLayout->addRow(QString(), m_birthDateUnknown);
    m_formLayout->addRow(tr("Płeć:"), m_genderCombo);
    m_formLayout->addRow(tr("Uwagi:"), m_notesEdit);

    m_formGroup->setLayout(m_formLayout);
    m_mainLayout->addWidget(m_formGroup);

    // Przyciski formularza
    m_formButtonsLayout = new QHBoxLayout();
    m_formButtonsLayout->setSpacing(12);

    m_addButton = new QPushButton(tr("Dodaj pacjenta"), this);
    m_addButton->setObjectName(QStringLiteral("patientSave"));
    gui::navigation::configureButton(*m_addButton, gui::navigation::ButtonRole::Primary,
        QStringLiteral("list-add"), QStyle::SP_DialogApplyButton);
    m_addButton->setToolTip(tr("Dodaj nowego pacjenta"));
    m_addButton->setMinimumHeight(35);
    m_addButton->setFont(QFont("Arial", 7, QFont::Bold));
    
    m_editButton = new QPushButton(tr("Edytuj"), this);
    m_editButton->setObjectName(QStringLiteral("patientEdit"));
    gui::navigation::configureButton(*m_editButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("document-edit"), QStyle::SP_FileDialogDetailedView);
    m_editButton->setToolTip(tr("Edytuj wybranego pacjenta"));
    m_editButton->setEnabled(false);
    m_editButton->setMinimumHeight(35);
    m_editButton->setFont(QFont("Arial", 7));
    
    m_deleteButton = new QPushButton(tr("Usuń"), this);
    m_deleteButton->setObjectName(QStringLiteral("patientDelete"));
    gui::navigation::configureButton(*m_deleteButton, gui::navigation::ButtonRole::Destructive,
        QStringLiteral("edit-delete"), QStyle::SP_TrashIcon);
    m_deleteButton->setToolTip(tr("Usuń wybranego pacjenta"));
    m_deleteButton->setEnabled(false);
    m_deleteButton->setMinimumHeight(35);
    m_deleteButton->setFont(QFont("Arial", 7));
    
    m_clearButton = new QPushButton(tr("Wyczyść formularz"), this);
    m_clearButton->setObjectName(QStringLiteral("patientCancel"));
    gui::navigation::configureButton(*m_clearButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("edit-clear"), QStyle::SP_DialogResetButton);
    m_clearButton->setToolTip(tr("Wyczyść formularz"));
    m_clearButton->setAccessibleDescription(m_clearButton->toolTip());
    m_clearButton->setMinimumHeight(35);
    m_clearButton->setFont(QFont("Arial", 7));

    m_formButtonsLayout->addWidget(m_addButton);
    m_formButtonsLayout->addWidget(m_editButton);
    m_formButtonsLayout->addWidget(m_deleteButton);
    m_formButtonsLayout->addWidget(m_clearButton);
    m_icfMenuButton = new QToolButton(this);
    m_icfMenuButton->setObjectName(QStringLiteral("patientIcfMenu"));
    gui::navigation::configureButton(*m_icfMenuButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("document-properties"), QStyle::SP_FileDialogInfoView);
    m_icfMenuButton->setText(tr("Oceny ICF…"));
    m_icfMenuButton->setMinimumHeight(35);
    m_icfMenuButton->setPopupMode(QToolButton::InstantPopup);
    auto* icfMenu = new QMenu(m_icfMenuButton);
    icfMenu->setAccessibleName(tr("Oceny ICF"));
    auto* assess = icfMenu->addAction(tr("Ocena funkcjonalna ICF"));
    assess->setObjectName(QStringLiteral("patientIcfAssessment"));
    connect(assess, &QAction::triggered, this, &PatientTab::openIcfAssessmentDialog);
    auto* history = icfMenu->addAction(tr("Historia ICF"));
    history->setObjectName(QStringLiteral("patientIcfHistory"));
    connect(history, &QAction::triggered, this, &PatientTab::openIcfAssessmentHistoryDialog);
    m_icfMenuButton->setMenu(icfMenu);
    m_formButtonsLayout->addWidget(m_icfMenuButton);
    m_formButtonsLayout->addStretch();

    m_mainLayout->addLayout(m_formButtonsLayout);
}

void PatientTab::setupPatientTable()
{
    m_tableGroup = new QGroupBox(tr("Lista Pacjentów"), this);
    m_tableGroup->setFont(QFont("Arial", 8, QFont::Bold));
    
    m_patientTable = new QTableWidget(this);
    m_patientTable->setObjectName(QStringLiteral("patientTable"));
    m_patientTable->setColumnCount(6);
    m_patientTable->setHorizontalHeaderLabels({
        tr("PESEL"), tr("Imię"), tr("Nazwisko"), 
        tr("Data ur."), tr("Płeć"), tr("Uwagi")
    });
    m_patientTable->setFont(QFont("Arial", 7));
    
    // Konfiguracja tabeli
    m_patientTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_patientTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_patientTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_patientTable->setAlternatingRowColors(true);
    m_patientTable->setSortingEnabled(true);
    m_patientTable->horizontalHeader()->setStretchLastSection(true);
    m_patientTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    m_patientTable->verticalHeader()->setVisible(false);
    m_patientTable->setMinimumHeight(250);
    
    // Domyślne szerokości kolumn
    m_patientTable->setColumnWidth(0, 120); // PESEL
    m_patientTable->setColumnWidth(1, 100); // Imię
    m_patientTable->setColumnWidth(2, 120); // Nazwisko
    m_patientTable->setColumnWidth(3, 100); // Data ur.
    m_patientTable->setColumnWidth(4, 80);  // Płeć
    // Kolumna 5 (Uwagi) rozciąga się
    
    m_searchEdit = new QLineEdit(m_tableGroup);
    m_searchEdit->setObjectName(QStringLiteral("patientSearch"));
    m_searchEdit->setAccessibleName(tr("Szukaj pacjenta"));
    m_searchEdit->setPlaceholderText(tr("Identyfikator, imię lub nazwisko"));
    m_searchEdit->setClearButtonEnabled(true);
    m_findNextButton = new QPushButton(tr("Znajdź następnego"), m_tableGroup);
    m_findNextButton->setObjectName(QStringLiteral("patientFindNext"));
    gui::navigation::configureButton(*m_findNextButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("edit-find"), QStyle::SP_FileDialogContentsView);
    m_findPreviousButton = new QPushButton(tr("Znajdź poprzedniego"), m_tableGroup);
    m_findPreviousButton->setObjectName(QStringLiteral("patientFindPrevious"));
    m_findPreviousButton->setAccessibleName(tr("Znajdź poprzednią pasującą kartotekę"));
    m_searchStatus = new QLabel(m_tableGroup);
    m_searchStatus->setObjectName(QStringLiteral("patientSearchStatus"));
    m_searchStatus->setTextFormat(Qt::PlainText);
    m_searchStatus->setWordWrap(true);
    auto* searchRow = new QHBoxLayout();
    searchRow->addWidget(m_searchEdit, 1);
    searchRow->addWidget(m_findPreviousButton);
    searchRow->addWidget(m_findNextButton);
    auto* tableLayout = new QVBoxLayout(m_tableGroup);
    tableLayout->addLayout(searchRow);
    tableLayout->addWidget(m_searchStatus);
    tableLayout->addWidget(m_patientTable);
    
    m_mainLayout->addWidget(m_tableGroup);
}

void PatientTab::setupButtons()
{
    m_actionButtonsLayout = new QHBoxLayout();
    m_actionButtonsLayout->setSpacing(12);

    m_fileMenuButton = new QToolButton(this);
    m_fileMenuButton->setObjectName(QStringLiteral("patientFileMenu"));
    gui::navigation::configureButton(*m_fileMenuButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("folder-open"), QStyle::SP_DirOpenIcon);
    m_fileMenuButton->setText(tr("Kartoteki CSV…"));
    m_fileMenuButton->setMinimumHeight(35);
    m_fileMenuButton->setPopupMode(QToolButton::InstantPopup);
    auto* files = new QMenu(m_fileMenuButton);
    files->setAccessibleName(tr("Kartoteki CSV"));
    auto* importAction = files->addAction(tr("Importuj kartoteki CSV…"));
    importAction->setObjectName(QStringLiteral("patientImport"));
    connect(importAction, &QAction::triggered, this, &PatientTab::importPatients);
    m_exportAction = files->addAction(tr("Eksportuj kartoteki CSV…"));
    m_exportAction->setObjectName(QStringLiteral("patientExport"));
    connect(m_exportAction, &QAction::triggered, this, &PatientTab::exportPatients);
    m_fileMenuButton->setMenu(files);
    m_actionButtonsLayout->addWidget(m_fileMenuButton);
    m_actionButtonsLayout->addStretch();

    m_mainLayout->addLayout(m_actionButtonsLayout);
}

void PatientTab::createConnections()
{
    connect(m_addButton, &QPushButton::clicked, this, &PatientTab::openAddPatientDialog);
    connect(m_editButton, &QPushButton::clicked, this, &PatientTab::editSelectedPatient);
    connect(m_deleteButton, &QPushButton::clicked, this, &PatientTab::deleteSelectedPatient);
    connect(m_clearButton, &QPushButton::clicked, this, &PatientTab::resetPatientForm);
    connect(m_patientTable, &QTableWidget::itemSelectionChanged, 
            this, &PatientTab::onSelectionChanged);
    connect(m_patientTable, &QTableWidget::cellDoubleClicked,
            this, &PatientTab::onTableRowDoubleClicked);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this] {
        m_searchStatus->clear();
        updateActionAvailability();
    });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &PatientTab::findNextPatient);
    connect(m_findNextButton, &QPushButton::clicked, this, &PatientTab::findNextPatient);
    connect(m_findPreviousButton, &QPushButton::clicked, this, &PatientTab::findPreviousPatient);
    // Restrict search shortcuts to the query field, not other application tabs.
    auto* nextShortcut = new QShortcut(QKeySequence(Qt::Key_F3), m_searchEdit);
    nextShortcut->setObjectName(QStringLiteral("patientSearchNextShortcut"));
    nextShortcut->setContext(Qt::WidgetShortcut);
    nextShortcut->setAutoRepeat(false);
    connect(nextShortcut, &QShortcut::activated, this, &PatientTab::findNextPatient);
    auto* previousShortcut = new QShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3), m_searchEdit);
    previousShortcut->setObjectName(QStringLiteral("patientSearchPreviousShortcut"));
    previousShortcut->setContext(Qt::WidgetShortcut);
    previousShortcut->setAutoRepeat(false);
    connect(previousShortcut, &QShortcut::activated, this, &PatientTab::findPreviousPatient);
    auto* clearShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), m_searchEdit);
    clearShortcut->setObjectName(QStringLiteral("patientSearchClearShortcut"));
    clearShortcut->setContext(Qt::WidgetShortcut);
    clearShortcut->setAutoRepeat(false);
    connect(clearShortcut, &QShortcut::activated, m_searchEdit, &QLineEdit::clear);
    m_searchEdit->setToolTip(tr("Enter lub F3: następna kartoteka; Shift+F3: poprzednia; Esc: wyczyść wyszukiwanie."));
    m_searchEdit->setAccessibleDescription(m_searchEdit->toolTip());
}

void PatientTab::setPatientIcfAssessment(const QString& pesel, const QJsonObject& assessment, const QJsonArray& history)
{
    const QString key = pesel.trimmed();
    if (key.isEmpty()) return;
    if (assessment.isEmpty()) m_icfAssessments.remove(key);
    else m_icfAssessments.insert(key, assessment);
    m_icfAssessmentHistories.insert(key, history);
}

void PatientTab::openIcfAssessmentHistoryDialog()
{
    if (m_isEditMode) return;
    const QString pesel = getCurrentPatientPesel().trimmed();
    if (pesel.isEmpty()) return;

    const QJsonArray history = m_icfAssessmentHistories.value(pesel);
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Historia ocen funkcjonalnych ICF"));
    dialog.resize(760, 480);
    auto* layout = new QVBoxLayout(&dialog);
    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels({tr("Data oceny"), tr("Ocenione domeny"), tr("Opis / priorytety")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->setRowCount(history.size());
    for (int row = 0; row < history.size(); ++row) {
        const QJsonObject assessment = history.at(row).toObject();
        const QDateTime date = QDateTime::fromString(
            assessment.value(QStringLiteral("assessed_at")).toString(), Qt::ISODateWithMs);
        const QJsonObject responses = assessment.value(QStringLiteral("responses")).toObject();
        int assessed = 0;
        for (auto it = responses.constBegin(); it != responses.constEnd(); ++it) {
            const QJsonObject response = it.value().toObject();
            const int qualifier = response.contains(QStringLiteral("qualifier"))
                ? response.value(QStringLiteral("qualifier")).toInt(-99)
                : response.value(QStringLiteral("performance")).toInt(-99);
            const int capacity = response.value(QStringLiteral("capacity")).toInt(-99);
            const int extent = response.value(QStringLiteral("extent")).toInt(-99);
            if (qualifier != -99 || capacity != -99 || extent != -99) ++assessed;
        }
        table->setItem(row, 0, new QTableWidgetItem(
            date.isValid() ? date.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")) : tr("Brak daty")));
        table->setItem(row, 1, new QTableWidgetItem(QString::number(assessed)));
        table->setItem(row, 2, new QTableWidgetItem(
            assessment.value(QStringLiteral("narrative")).toString()));
    }
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(table);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    buttons->button(QDialogButtonBox::Close)->setText(tr("Zamknij"));
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (history.isEmpty())
        layout->insertWidget(0, new QLabel(tr("Brak zapisanych ocen ICF."), &dialog));
    dialog.exec();
}

void PatientTab::openIcfAssessmentDialog()
{
    if (m_isEditMode) return;
    const QString pesel = getCurrentPatientPesel().trimmed();
    if (pesel.isEmpty()) {
        QMessageBox::information(this, tr("Ocena ICF"), tr("Najpierw wybierz pacjenta z listy."));
        return;
    }

    struct Question { const char* code; const char* label; int domain; };
    static const Question questions[] = {
        {"b130", "Czy występuje obniżenie energii, napędu lub zwiększona męczliwość?", 0},
        {"b134", "Czy sen jest zaburzony i wpływa na codzienne funkcjonowanie?", 0}, {"b152", "Czy występują trudności w regulacji emocji?", 0},
        {"b280", "Czy pacjent odczuwa ból? Jak często i jak silny?", 0}, {"b710", "Czy zakres lub płynność ruchu stawów są ograniczone?", 0},
        {"b730", "Czy osłabienie siły mięśni utrudnia czynności?", 0}, {"b455", "Czy wysiłek powoduje nadmierną duszność, zmęczenie lub ograniczenie aktywności?", 0},
        {"d410", "Czy pacjent samodzielnie zmienia pozycję: siada, wstaje, kładzie się?", 1},
        {"d415", "Czy pacjent utrzymuje pozycję siedzącą i stojącą bez podparcia?", 1}, {"d430", "Czy podnosi i przenosi przedmioty codziennego użytku?", 1},
        {"d450", "Czy chodzi po domu i poza domem? Jaki dystans pokonuje?", 1}, {"d455", "Czy pokonuje schody, wzniesienia i inne przeszkody?", 1},
        {"d510", "Czy samodzielnie myje całe ciało?", 1}, {"d520", "Czy samodzielnie wykonuje codzienną pielęgnację ciała?", 1},
        {"d540", "Czy samodzielnie zakłada i zdejmuje ubranie oraz obuwie?", 1}, {"d550", "Czy samodzielnie spożywa posiłki?", 1}, {"d560", "Czy samodzielnie przyjmuje napoje?", 1},
        {"d640", "Czy wykonuje typowe prace domowe i obowiązki?", 1}, {"d850", "Czy stan zdrowia ogranicza wykonywanie pracy zarobkowej?", 1},
        {"d920", "Czy uczestniczy w rekreacji, hobby i życiu społecznym?", 1},
        {"e115", "Czy sprzęt i technologie codziennego użytku pomagają, czy utrudniają funkcjonowanie?", 2},
        {"e120", "Czy dostępne pomoce do przemieszczania się są odpowiednie i dostępne?", 2},
        {"e150", "Czy bariery architektoniczne ograniczają dostęp do budynków i usług?", 2},
        {"e310", "Czy rodzina zapewnia potrzebne wsparcie?", 2}, {"e355", "Czy personel ochrony zdrowia zapewnia dostępne i odpowiednie wsparcie?", 2},
        {"e580", "Czy dostęp do świadczeń zdrowotnych wspiera proces leczenia i rehabilitacji?", 2},
        {"s730", "Czy występują zmiany struktury kończyny górnej?", 3},
        {"s750", "Czy występują zmiany struktury kończyny dolnej?", 3},
        {"s760", "Czy występują zmiany struktury tułowia lub kręgosłupa?", 3},
        {"s770", "Czy występują inne zmiany struktur układu mięśniowo-szkieletowego?", 3}
    };

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Ocena stanu funkcjonalnego — ICF"));
    dialog.resize(820, 760);
    auto* root = new QVBoxLayout(&dialog);
    auto* intro = new QLabel(
        tr("Pytania przesiewowo-opisowe oparte na domenach ICF. Oceń funkcjonowanie pacjenta "
           "w typowym okresie ostatnich 30 dni, uwzględniając jego własną perspektywę. "
           "Kwestionariusz wspiera opis kliniczny i nie zastępuje pełnego, standaryzowanego Core Set ICF."),
        &dialog);
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto* scroll = new QScrollArea(&dialog);
    scroll->setWidgetResizable(true);
    auto* content = new QWidget(scroll);
    auto* contentLayout = new QVBoxLayout(content);
    const QJsonObject previous = m_icfAssessments.value(pesel);
    const QJsonObject previousResponses = previous.value(QStringLiteral("responses")).toObject();
    QHash<QString, QComboBox*> qualifiers, capacities, performances;
    QHash<QString, QComboBox*> structureExtent, structureNature, structureLocation;

    auto addDomain = [&](int domain, const QString& title) {
        auto* group = new QGroupBox(title, content);
        auto* form = new QFormLayout(group);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        contentLayout->addWidget(group);
        for (const Question& question : questions) {
            if (question.domain != domain) continue;
            const QString code = QString::fromLatin1(question.code);
            const QString label = QStringLiteral("%1 — %2").arg(code, QString::fromUtf8(question.label));
            const QJsonObject old = previousResponses.value(code).toObject();
            if (domain == 3) {
                auto* row = new QWidget(group);
                auto* rowLayout = new QHBoxLayout(row);
                rowLayout->setContentsMargins(0, 0, 0, 0);
                auto makeQualifier = [&](const QStringList& labels, const QList<int>& values,
                                         const QString& key, int fallback) {
                    auto* combo = new QComboBox(row);
                    for (int i = 0; i < labels.size(); ++i)
                        combo->addItem(labels.at(i), values.at(i));
                    combo->setCurrentIndex(combo->findData(old.value(key).toInt(fallback)));
                    return combo;
                };
                const QStringList extentLabels = {tr("Nie oceniono"), tr("0 — brak"), tr("1 — niewielkie"),
                    tr("2 — umiarkowane"), tr("3 — znaczne"), tr("4 — całkowite"),
                    tr("8 — nieokreślone"), tr("9 — nie dotyczy")};
                const QList<int> extentValues = {-99, 0, 1, 2, 3, 4, 8, 9};
                const QStringList natureLabels = {tr("Nie oceniono"), tr("0 — brak zmiany"),
                    tr("1 — brak części"), tr("2 — część dodatkowa"), tr("3 — nieprawidłowy wymiar"),
                    tr("4 — przerwanie ciągłości"), tr("5 — przemieszczenie"), tr("6 — odchylenie położenia"),
                    tr("7 — zmiana jakościowa"), tr("8 — nieokreślona"), tr("9 — nie dotyczy")};
                const QList<int> natureValues = {-99, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
                const QStringList locationLabels = {tr("Nie oceniono"), tr("0 — więcej niż jeden obszar"),
                    tr("1 — prawa strona"), tr("2 — lewa strona"), tr("3 — obustronnie"),
                    tr("4 — z przodu"), tr("5 — z tyłu"), tr("6 — bliżej tułowia"),
                    tr("7 — dalej od tułowia"), tr("8 — nieokreślona"), tr("9 — nie dotyczy")};
                const QList<int> locationValues = {-99, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
                auto* extent = makeQualifier(extentLabels, extentValues, QStringLiteral("extent"),
                    old.value(QStringLiteral("qualifier")).toInt(-99));
                auto* nature = makeQualifier(natureLabels, natureValues, QStringLiteral("nature"), -99);
                auto* location = makeQualifier(locationLabels, locationValues, QStringLiteral("location"), -99);
                rowLayout->addWidget(new QLabel(tr("Zakres:"), row));
                rowLayout->addWidget(extent, 1);
                rowLayout->addWidget(new QLabel(tr("Charakter:"), row));
                rowLayout->addWidget(nature, 1);
                rowLayout->addWidget(new QLabel(tr("Lokalizacja:"), row));
                rowLayout->addWidget(location, 1);
                form->addRow(label, row);
                structureExtent.insert(code, extent);
                structureNature.insert(code, nature);
                structureLocation.insert(code, location);
            } else if (domain == 1) {
                auto* row = new QWidget(group);
                auto* rowLayout = new QHBoxLayout(row);
                rowLayout->setContentsMargins(0, 0, 0, 0);
                auto* performance = new QComboBox(row);
                auto* capacity = new QComboBox(row);
                const QStringList optionLabels = {
                    tr("Nie oceniono"), tr("0 — brak trudności"), tr("1 — trudność niewielka"),
                    tr("2 — trudność umiarkowana"), tr("3 — trudność znaczna"),
                    tr("4 — trudność całkowita"), tr("8 — nieokreślona"),
                    tr("9 — nie dotyczy")
                };
                const QList<int> optionValues = {-99, 0, 1, 2, 3, 4, 8, 9};
                for (int i = 0; i < optionLabels.size(); ++i) {
                    performance->addItem(optionLabels.at(i), optionValues.at(i));
                    capacity->addItem(optionLabels.at(i), optionValues.at(i));
                }
                performance->setCurrentIndex(performance->findData(
                    old.value(QStringLiteral("performance")).toInt(-99)));
                capacity->setCurrentIndex(capacity->findData(
                    old.value(QStringLiteral("capacity")).toInt(-99)));
                rowLayout->addWidget(new QLabel(tr("Wykonanie:"), row));
                rowLayout->addWidget(performance, 1);
                rowLayout->addWidget(new QLabel(tr("Zdolność:"), row));
                rowLayout->addWidget(capacity, 1);
                form->addRow(label, row);
                performances.insert(code, performance);
                capacities.insert(code, capacity);
            } else {
                auto* combo = new QComboBox(group);
                if (domain == 2) {
                    const QStringList labels = {tr("Nie oceniono"), tr("0 — brak bariery i ułatwienia"), tr("-1 — niewielka bariera"),
                        tr("-2 — umiarkowana bariera"), tr("-3 — znaczna bariera"),
                        tr("-4 — całkowita bariera"), tr("+1 — niewielki ułatwiacz"),
                        tr("+2 — umiarkowany ułatwiacz"), tr("+3 — znaczny ułatwiacz"),
                        tr("+4 — zasadniczy ułatwiacz"), tr("-8 — bariera, stopień nieokreślony"),
                        tr("+8 — ułatwiacz, stopień nieokreślony"), tr("9 — nie dotyczy")};
                    const QList<int> values = {-99, 0, -1, -2, -3, -4, 1, 2, 3, 4, -8, 8, 9};
                    for (int i = 0; i < labels.size(); ++i) combo->addItem(labels.at(i), values.at(i));
                    combo->setCurrentIndex(combo->findData(old.value(QStringLiteral("qualifier")).toInt(-99)));
                } else {
                    const QStringList labels = {tr("Nie oceniono"), tr("0 — brak problemu"), tr("1 — problem niewielki"),
                        tr("2 — problem umiarkowany"), tr("3 — problem znaczny"),
                        tr("4 — problem całkowity"), tr("8 — nieokreślony"), tr("9 — nie dotyczy")};
                    const QList<int> values = {-99, 0, 1, 2, 3, 4, 8, 9};
                    for (int i = 0; i < labels.size(); ++i) combo->addItem(labels.at(i), values.at(i));
                    combo->setCurrentIndex(combo->findData(old.value(QStringLiteral("qualifier")).toInt(-99)));
                }
                form->addRow(label, combo);
                qualifiers.insert(code, combo);
            }
        }
    };
    addDomain(0, tr("Funkcje organizmu — kody b"));
    addDomain(1, tr("Aktywność i uczestniczenie — kody d"));
    addDomain(2, tr("Czynniki środowiskowe — kody e"));
    addDomain(3, tr("Struktury ciała — kody s"));

    auto* notesGroup = new QGroupBox(tr("Kontekst, mocne strony i priorytety pacjenta"), content);
    auto* notesLayout = new QVBoxLayout(notesGroup);
    auto* notes = new QTextEdit(notesGroup);
    notes->setPlaceholderText(tr("Czynniki osobiste (np. wiek, nawyki, motywacja), priorytety, cele, zasoby i oczekiwania pacjenta"));
    notes->setPlainText(previous.value(QStringLiteral("narrative")).toString());
    notes->setMinimumHeight(90);
    notesLayout->addWidget(notes);
    contentLayout->addWidget(notesGroup);
    contentLayout->addStretch(1);
    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText(tr("Zapisz ocenę"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Anuluj"));
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return;

    QJsonObject responses;
    for (auto it = qualifiers.constBegin(); it != qualifiers.constEnd(); ++it)
        responses.insert(it.key(), QJsonObject{{QStringLiteral("qualifier"), it.value()->currentData().toInt()}});
    for (auto it = performances.constBegin(); it != performances.constEnd(); ++it)
        responses.insert(it.key(), QJsonObject{
            {QStringLiteral("performance"), it.value()->currentData().toInt()},
            {QStringLiteral("capacity"), capacities.value(it.key())->currentData().toInt()}
        });
    for (auto it = structureExtent.constBegin(); it != structureExtent.constEnd(); ++it)
        responses.insert(it.key(), QJsonObject{
            {QStringLiteral("extent"), it.value()->currentData().toInt()},
            {QStringLiteral("nature"), structureNature.value(it.key())->currentData().toInt()},
            {QStringLiteral("location"), structureLocation.value(it.key())->currentData().toInt()}
        });

    const QJsonObject assessment{
        {QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces)},
        {QStringLiteral("schema"), QStringLiteral("icf-functional-screening-v1")},
        {QStringLiteral("assessed_at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
        {QStringLiteral("reference_period_days"), 30},
        {QStringLiteral("responses"), responses},
        {QStringLiteral("narrative"), notes->toPlainText().trimmed()}
    };
    m_icfAssessments.insert(pesel, assessment);
    emit patientIcfAssessmentChanged(pesel, assessment);
    QMessageBox::information(this, tr("Ocena ICF"),
        tr("Ocena została przekazana do zapisania w kartotece pacjenta."));
}

void PatientTab::fillGenderCombo(QComboBox* combo)
{
    combo->clear();
    combo->addItem(tr("Mężczyzna"), "M");
    combo->addItem(tr("Kobieta"), "K");
    combo->addItem(tr("Inna"), "I");
    combo->addItem(tr("Nie podano"), QStringLiteral(""));
}

bool PatientTab::validatePesel(const QString& pesel)
{
    if (pesel.length() != 11)
        return false;
    
    for (const QChar& c : pesel) {
        if (!c.isDigit())
            return false;
    }
    
    // Prosta walidacja sumy kontrolnej PESEL
    int weights[] = {1, 3, 7, 9, 1, 3, 7, 9, 1, 3};
    int sum = 0;
    
    for (int i = 0; i < 10; ++i) {
        sum += pesel[i].digitValue() * weights[i];
    }
    
    int controlSum = sum % 10;
    int controlDigit = 10 - controlSum;
    if (controlDigit == 10)
        controlDigit = 0;
    
    return controlDigit == pesel[10].digitValue();
}

int PatientTab::findPatientByPesel(const QString& pesel)
{
    for (int row = 0; row < m_patientTable->rowCount(); ++row) {
        if (m_patientTable->item(row, 0) && m_patientTable->item(row, 0)->text() == pesel) {
            return row;
        }
    }
    return -1;
}

int PatientTab::selectedPatientRow() const
{
    const auto rows = m_patientTable->selectionModel()->selectedRows();
    if (rows.size() != 1) return -1;
    const int row = rows.first().row();
    for (int col = 0; col < 6; ++col)
        if (!m_patientTable->item(row, col)) return -1;
    return row;
}

void PatientTab::updateActionAvailability()
{
    const bool selected = selectedPatientRow() >= 0;
    m_editButton->setEnabled(selected && !m_isEditMode);
    m_deleteButton->setEnabled(selected && !m_isEditMode);
    m_icfMenuButton->setEnabled(selected && !m_isEditMode);
    m_fileMenuButton->setEnabled(!m_isEditMode);
    m_exportAction->setEnabled(!m_isEditMode && patientCount() > 0);
    m_searchEdit->setEnabled(!m_isEditMode);
    const bool canSearch = !m_isEditMode && patientCount() > 0 &&
                           !patientSearchKey(m_searchEdit->text()).trimmed().isEmpty();
    m_findNextButton->setEnabled(canSearch);
    m_findPreviousButton->setEnabled(canSearch);
}

void PatientTab::findNextPatient()
{
    findPatientInDirection(true);
}

void PatientTab::findPreviousPatient()
{
    findPatientInDirection(false);
}

void PatientTab::findPatientInDirection(bool forward)
{
    if (m_isEditMode || m_deleteConfirmationActive) return;
    const auto terms = patientSearchKey(m_searchEdit->text()).simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    const int count = patientCount();
    if (terms.isEmpty() || count == 0) return;
    const int current = selectedPatientRow();
    int row = current < 0 ? (forward ? count - 1 : 0) : current;
    for (int step = 0; step < count; ++step) {
        row = forward ? (row == count - 1 ? 0 : row + 1)
                      : (row == 0 ? count - 1 : row - 1);
        const auto* key = m_patientTable->item(row, 0);
        const auto* first = m_patientTable->item(row, 1);
        const auto* last = m_patientTable->item(row, 2);
        if (!key || key->text().isEmpty() || !first || !last) continue;
        const QString candidate = patientSearchKey(key->text() + QLatin1Char(' ') + first->text() +
                                                   QLatin1Char(' ') + last->text());
        bool matches = true;
        for (const auto& term : terms) {
            if (!candidate.contains(term)) {
                matches = false;
                break;
            }
        }
        if (!matches) continue;
        const QString identity = key->text();
        m_patientTable->selectRow(row);
        const int selected = selectedPatientRow();
        if (selected >= 0 && m_patientTable->item(selected, 0)->text() == identity) {
            m_patientTable->scrollToItem(m_patientTable->item(selected, 0));
            m_searchStatus->setText(tr("Znaleziono pasującą kartotekę."));
        } else {
            m_searchStatus->setText(tr("Zaznaczenie zmieniło się podczas wyszukiwania."));
        }
        return;
    }
    m_searchStatus->setText(tr("Nie znaleziono pasującej kartoteki."));
}

void PatientTab::resetPatientForm()
{
    m_isEditMode = false;
    m_editPesel.clear();
    m_peselEdit->setReadOnly(false);
    m_peselEdit->clear();
    m_peselEdit->setMaxLength(11);
    m_firstNameEdit->clear();
    m_lastNameEdit->clear();
    m_notesEdit->clear();
    m_birthDateEdit->setDate(QDate::currentDate().addYears(-18));
    m_birthDateUnknown->setChecked(false);
    // Remove any temporary archival value before editing another record.
    fillGenderCombo(m_genderCombo);
    m_genderCombo->setCurrentIndex(0);
    m_addButton->setText(tr("Dodaj pacjenta"));
    gui::navigation::configureButton(*m_addButton, gui::navigation::ButtonRole::Primary,
        QStringLiteral("list-add"), QStyle::SP_DialogApplyButton);
    m_addButton->setToolTip(tr("Dodaj nowego pacjenta"));
    m_clearButton->setText(tr("Wyczyść formularz"));
    gui::navigation::configureButton(*m_clearButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("edit-clear"), QStyle::SP_DialogResetButton);
    m_clearButton->setToolTip(tr("Wyczyść pola formularza bez usuwania kartoteki"));
    m_clearButton->setAccessibleDescription(m_clearButton->toolTip());
    m_patientTable->setEnabled(true);
    updateActionAvailability();
}

void PatientTab::writePatientRow(int row, const QString& pesel, const QString& firstName,
                                 const QString& lastName, const QDate& birthDate,
                                 const QString& gender, const QString& notes)
{
    // Do not let sorting move a partially filled row to another position.
    // Suppress selection notifications until all six cells are consistent.
    const QSignalBlocker blocker(m_patientTable);
    const bool sorting = m_patientTable->isSortingEnabled();
    if (sorting) m_patientTable->setSortingEnabled(false);
    if (row < 0) {
        row = m_patientTable->rowCount();
        m_patientTable->insertRow(row);
    }
    const QStringList values{pesel, firstName, lastName, birthDate.toString("yyyy-MM-dd"), gender, notes};
    for (int col = 0; col < values.size(); ++col) {
        auto* item = m_patientTable->item(row, col);
        if (item) item->setText(values.at(col));
        else m_patientTable->setItem(row, col, new QTableWidgetItem(values.at(col)));
    }
    if (sorting) m_patientTable->setSortingEnabled(true);
}

void PatientTab::addPatient(const QString& pesel, const QString& firstName,
                           const QString& lastName, const QDate& birthDate,
                           const QString& gender, const QString& notes)
{
    if (findPatientByPesel(pesel) >= 0) {
        QMessageBox::warning(this, tr("Błąd"),
                            tr("Pacjent z tym numerem PESEL już istnieje."));
        return;
    }
    const QString noteText = notes.isNull() ? m_notesEdit->toPlainText() : notes;
    writePatientRow(-1, pesel, firstName, lastName, birthDate, gender, noteText);
    emit patientAdded(pesel, firstName, lastName);
    emit patientRecordChanged(pesel, firstName, lastName, birthDate, gender, noteText);
    updateActionAvailability();
}

int PatientTab::patientCount() const
{
    return m_patientTable->rowCount();
}

void PatientTab::clearAllPatients()
{
    if (m_isEditMode || m_deleteConfirmationActive) return;
    if (m_patientTable->rowCount() == 0) return;
    const QScopedValueRollback<bool> confirming(m_deleteConfirmationActive, true);
    // Capture identities, not mutable row positions, before the modal dialog.
    const auto patientKeys = [this]() {
        QStringList keys;
        for (int row = 0; row < m_patientTable->rowCount(); ++row) {
            const auto* item = m_patientTable->item(row, 0);
            if (!item || item->text().isEmpty()) return QStringList{};
            keys.append(item->text());
        }
        keys.sort();
        return keys;
    };
    const QStringList confirmedKeys = patientKeys();
    if (confirmedKeys.isEmpty()) return;
    if (!gui::confirmDestructiveAction(this, tr("Usuwanie kartotek"),
            tr("Usunąć wszystkie kartoteki z bieżącej listy (%1)?").arg(confirmedKeys.size()),
            tr("Ta operacja zgłasza usunięcie kartotek do repozytorium danych. Nie jest zwykłym czyszczeniem widoku.")))
        return;
    // Timers and queued signals can still change state during exec().
    if (m_isEditMode || patientKeys() != confirmedKeys) return;
    {
        const QSignalBlocker blocker(m_patientTable);
        m_patientTable->setRowCount(0);
        m_patientTable->clearSelection();
        m_patientTable->setCurrentCell(-1, -1);
    }
    for (const auto& key : confirmedKeys) emit patientRecordDeleted(key);
    resetPatientForm();
    onSelectionChanged();
}

bool PatientTab::exportToCSV(const QString& filename)
{
    if (m_isEditMode || m_patientTable->rowCount() == 0) return false;
    QSaveFile file(filename);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    
    QTextStream out(&file);
    out.setCodec("UTF-8");
    
    // Nagłówek
    out << "PESEL,Imie,Nazwisko,Data_Urodzenia,Plec,Uwagi\n";
    
    // Dane
    for (int row = 0; row < m_patientTable->rowCount(); ++row) {
        QString pesel = m_patientTable->item(row, 0)->text();
        QString firstName = m_patientTable->item(row, 1)->text();
        QString lastName = m_patientTable->item(row, 2)->text();
        QString birthDate = m_patientTable->item(row, 3)->text();
        QString gender = m_patientTable->item(row, 4)->text();
        QString notes = m_patientTable->item(row, 5) ? 
                       m_patientTable->item(row, 5)->text() : "";
        
        out << csvField(pesel) << "," << csvField(firstName) << "," << csvField(lastName) << ","
            << csvField(birthDate) << "," << csvField(gender) << "," << csvField(notes) << "\n";
    }
    
    out.flush();
    if (out.status() != QTextStream::Ok) return false;
    return file.commit();
}

bool PatientTab::importFromCSV(const QString& filename)
{
    if (m_isEditMode) return false;
    QFile file(filename);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray bytes = file.read(MaximumPatientCsvBytes + 1);
    if (file.error() != QFileDevice::NoError || bytes.size() > MaximumPatientCsvBytes ||
        !file.atEnd()) return false;
    QTextCodec::ConverterState conversion;
    const QString text = QTextCodec::codecForName("UTF-8")->toUnicode(
        bytes.constData(), bytes.size(), &conversion);
    if (conversion.invalidChars || conversion.remainingChars) return false;

    QVector<QStringList> rows;
    if (!parsePatientCsv(text, rows) || rows.size() < 2) return false;
    const QStringList legacyHeader{"PESEL", "Imie", "Nazwisko", "Data_Urodzenia", "Plec"};
    QStringList fullHeader = legacyHeader;
    fullHeader.append(QStringLiteral("Uwagi"));
    const int columns = rows.first().size();
    if (rows.first() != fullHeader && rows.first() != legacyHeader) return false;
    QSet<QString> identifiers;
    // Index the existing table once instead of scanning it for every input
    // record. The same set detects duplicates within the imported file.
    identifiers.reserve(m_patientTable->rowCount() + rows.size() - 1);
    for (int row = 0; row < m_patientTable->rowCount(); ++row) {
        const auto* item = m_patientTable->item(row, 0);
        if (item) identifiers.insert(item->text());
    }
    // Validate the entire input before changing the table or emitting any
    // persistence signal. Existing identities are never overwritten by import.
    for (int i = 1; i < rows.size(); ++i) {
        auto& fields = rows[i];
        if (fields.size() != columns) return false;
        fields[0] = fields.at(0).trimmed();
        if (fields.at(0).isEmpty() || fields.at(1).trimmed().isEmpty() ||
            fields.at(2).trimmed().isEmpty() || identifiers.contains(fields.at(0))) return false;
        const QString date = fields.at(3).trimmed();
        if (!date.isEmpty() && !QDate::fromString(date, Qt::ISODate).isValid()) return false;
        identifiers.insert(fields.at(0));
    }
    // Qt sorts immediately when sorting is enabled. Keep the table in
    // insertion order throughout the validated batch, then restore its
    // original sorting and update preferences once.
    const bool sorting = m_patientTable->isSortingEnabled();
    const bool updates = m_patientTable->updatesEnabled();
    if (sorting) m_patientTable->setSortingEnabled(false);
    if (updates) m_patientTable->setUpdatesEnabled(false);
    for (int i = 1; i < rows.size(); ++i) {
        const auto& fields = rows.at(i);
        // An explicitly empty note must not fall back to the edit form.
        const QString note = columns == 6 && !fields.at(5).isEmpty()
            ? fields.at(5) : QStringLiteral("");
        addPatient(fields.at(0), fields.at(1), fields.at(2),
                   QDate::fromString(fields.at(3).trimmed(), Qt::ISODate), fields.at(4), note);
    }
    if (sorting) {
        const QSignalBlocker blocker(m_patientTable);
        m_patientTable->setSortingEnabled(true);
    }
    if (updates) m_patientTable->setUpdatesEnabled(true);
    updateActionAvailability();
    return true;
}

void PatientTab::openAddPatientDialog()
{
    // Keep edit mode until validation and the row update have succeeded.
    // PESEL is the stable repository identity and cannot be changed here.
    // Walidacja danych
    QString pesel = m_peselEdit->text().trimmed();
    QString firstName = m_firstNameEdit->text().trimmed();
    QString lastName = m_lastNameEdit->text().trimmed();
    const QDate birthDate = m_birthDateUnknown->isChecked()
        ? QDate{} : m_birthDateEdit->date();
    QString gender = m_genderCombo->currentData().toString();
    
    if (pesel.isEmpty()) {
        QMessageBox::warning(this, tr("Błąd"), tr("Numer PESEL jest wymagany."));
        m_peselEdit->setFocus();
        return;
    }
    
    if (!m_isEditMode && !validatePesel(pesel)) {
        QMessageBox::warning(this, tr("Błąd"), 
                            tr("Nieprawidłowy numer PESEL. Sprawdź poprawność."));
        m_peselEdit->setFocus();
        return;
    }
    
    if (firstName.isEmpty()) {
        QMessageBox::warning(this, tr("Błąd"), tr("Imię jest wymagane."));
        m_firstNameEdit->setFocus();
        return;
    }
    
    if (lastName.isEmpty()) {
        QMessageBox::warning(this, tr("Błąd"), tr("Nazwisko jest wymagane."));
        m_lastNameEdit->setFocus();
        return;
    }
    
    if (m_isEditMode) {
        const int row = findPatientByPesel(m_editPesel);
        if (row < 0 || pesel != m_editPesel) {
            QMessageBox::warning(this, tr("Błąd edycji"), tr("Kartoteka zmieniła się. Anuluj edycję i wybierz ją ponownie."));
            return;
        }
        const QString notes = m_notesEdit->toPlainText();
        writePatientRow(row, pesel, firstName, lastName, birthDate, gender, notes);
        emit patientUpdated(findPatientByPesel(pesel));
        emit patientRecordChanged(pesel, firstName, lastName, birthDate, gender, notes);
    } else {
        if (findPatientByPesel(pesel) >= 0) {
            QMessageBox::warning(this, tr("Błąd"), tr("Pacjent z tym numerem PESEL już istnieje."));
            return;
        }
        addPatient(pesel, firstName, lastName, birthDate, gender, m_notesEdit->toPlainText());
    }
    resetPatientForm();
}

void PatientTab::editSelectedPatient()
{
    if (m_isEditMode) return;
    int currentRow = selectedPatientRow();
    if (currentRow < 0) {
        QMessageBox::information(this, tr("Informacja"), 
                                tr("Wybierz pacjenta z listy do edycji."));
        return;
    }
    
    // Wczytanie danych do formularza
    const QString storedIdentifier = m_patientTable->item(currentRow, 0)->text();
    // Imported identifiers may be longer than a newly entered PESEL.
    m_peselEdit->setMaxLength(qMax(11, storedIdentifier.size()));
    m_peselEdit->setText(storedIdentifier);
    m_firstNameEdit->setText(m_patientTable->item(currentRow, 1)->text());
    m_lastNameEdit->setText(m_patientTable->item(currentRow, 2)->text());
    
    QDate birthDate = QDate::fromString(m_patientTable->item(currentRow, 3)->text(), "yyyy-MM-dd");
    // Older CSV records can contain no birth date. Do not retain the
    // previous editor value or silently replace an unknown date on save.
    m_birthDateEdit->setDate(birthDate.isValid()
        ? birthDate : QDate::currentDate().addYears(-18));
    m_birthDateUnknown->setChecked(!birthDate.isValid());
    
    QString gender = m_patientTable->item(currentRow, 4)->text();
    int genderIndex = m_genderCombo->findData(gender);
    if (genderIndex < 0) {
        // Preserve the exact historical code unless explicitly replaced.
        m_genderCombo->addItem(tr("Wartość archiwalna: %1").arg(gender), gender);
        genderIndex = m_genderCombo->count() - 1;
    }
    m_genderCombo->setCurrentIndex(genderIndex);
    
    m_notesEdit->setPlainText(m_patientTable->item(currentRow, 5)->text());
    m_editPesel = m_patientTable->item(currentRow, 0)->text();
    m_isEditMode = true;
    m_peselEdit->setReadOnly(true);
    m_addButton->setText(tr("Zapisz zmiany"));
    gui::navigation::configureButton(*m_addButton, gui::navigation::ButtonRole::Primary,
        QStringLiteral("document-save"), QStyle::SP_DialogSaveButton);
    m_addButton->setToolTip(tr("Zapisz zmiany istniejącej kartoteki"));
    m_clearButton->setText(tr("Anuluj edycję"));
    gui::navigation::configureButton(*m_clearButton, gui::navigation::ButtonRole::Secondary,
        QStringLiteral("edit-undo"), QStyle::SP_DialogCancelButton);
    m_clearButton->setToolTip(tr("Porzuć niezapisane zmiany formularza"));
    m_clearButton->setAccessibleDescription(m_clearButton->toolTip());
    m_patientTable->setEnabled(false);
    updateActionAvailability();
    m_firstNameEdit->setFocus();
}

void PatientTab::deleteSelectedPatient()
{
    if (m_isEditMode || m_deleteConfirmationActive) return;
    const QScopedValueRollback<bool> confirming(m_deleteConfirmationActive, true);
    int currentRow = selectedPatientRow();
    if (currentRow < 0) {
        QMessageBox::information(this, tr("Informacja"), 
                                tr("Wybierz pacjenta z listy do usunięcia."));
        return;
    }
    
    const QString deletedPesel = m_patientTable->item(currentRow, 0)->text();
    if (!gui::confirmDestructiveAction(this, tr("Usuwanie kartoteki"),
            tr("Usunąć wybraną kartotekę?"),
            tr("Ta operacja zgłasza usunięcie kartoteki do repozytorium danych.")))
        return;
    currentRow = findPatientByPesel(deletedPesel);
    if (m_isEditMode || currentRow < 0 || currentRow != selectedPatientRow()) return;
    {
        const QSignalBlocker blocker(m_patientTable);
        m_patientTable->removeRow(currentRow);
        m_patientTable->clearSelection();
        m_patientTable->setCurrentCell(-1, -1);
    }
    emit patientRemoved(currentRow);
    emit patientRecordDeleted(deletedPesel);
    resetPatientForm();
    onSelectionChanged();
}

void PatientTab::exportPatients()
{
    if (m_isEditMode) return;
    if (m_patientTable->rowCount() == 0) {
        QMessageBox::information(this, tr("Informacja"), 
                                tr("Brak pacjentów do eksportu."));
        return;
    }
    
    QString defaultName = QString("pacjenci_%1.csv").arg(
        QDate::currentDate().toString("yyyy-MM-dd"));
    
    QString filename = QFileDialog::getSaveFileName(
        this, tr("Eksportuj dane pacjentów"), 
        defaultName,
        tr("Pliki CSV (*.csv);;Wszystkie pliki (*)"));
    
    if (filename.isEmpty() || m_isEditMode || m_patientTable->rowCount() == 0)
        return;
    
    if (!filename.endsWith(".csv", Qt::CaseInsensitive)) {
        filename += ".csv";
    }
    
    if (exportToCSV(filename)) {
        QMessageBox::information(this, tr("Sukces"), 
                                tr("Dane pacjentów zostały wyeksportowane."));
    } else {
        QMessageBox::critical(this, tr("Błąd"), 
                             tr("Nie udało się wyeksportować danych."));
    }
}

void PatientTab::importPatients()
{
    if (m_isEditMode) return;
    QString filename = QFileDialog::getOpenFileName(
        this, tr("Importuj dane pacjentów"), 
        QString(),
        tr("Pliki CSV (*.csv);;Wszystkie pliki (*)"));
    
    if (filename.isEmpty() || m_isEditMode)
        return;
    
    if (importFromCSV(filename)) {
        QMessageBox::information(this, tr("Sukces"), 
                                tr("Dane pacjentów zostały zaimportowane."));
    } else {
        QMessageBox::critical(this, tr("Błąd"), 
                             tr("Nie udało się zaimportować danych."));
    }
}

void PatientTab::clearTable()
{
    clearAllPatients();
}

void PatientTab::onSelectionChanged()
{
    const auto revision = ++m_selectionRevision;
    // Search publishes its result after selection; unrelated changes retire it.
    m_searchStatus->clear();
    updateActionAvailability();
    if (revision != m_selectionRevision) return;
    const int currentRow = selectedPatientRow();
    const bool hasSelection = currentRow >= 0;
    
    // Emituj sygnał patientSelected gdy wybrano pacjenta
    if (hasSelection) {
        QString pesel = m_patientTable->item(currentRow, 0)->text();
        QString firstName = m_patientTable->item(currentRow, 1)->text();
        QString lastName = m_patientTable->item(currentRow, 2)->text();
        
        // Ustaw aktualnie załadowanego pacjenta
        m_currentPatientPesel = pesel;
        m_currentPatientDataPath = biofeedback::runtime::patientDirectory(pesel);
        
        emit patientSelected(pesel, firstName, lastName);
        // A direct receiver may synchronously select another record or clear
        // selection. Let that newer notification own the context publication.
        if (revision != m_selectionRevision) return;
        emit currentPatientChanged(m_currentPatientPesel, m_currentPatientDataPath);
    } else if (!m_currentPatientPesel.isEmpty()) {
        m_currentPatientPesel.clear();
        m_currentPatientDataPath.clear();
        emit currentPatientChanged(QString(), QString());
    }
}

void PatientTab::onTableRowDoubleClicked(int row, int column)
{
    // Reject invalid coordinates before changing selection or opening an editor.
    if (m_isEditMode || row < 0 || row >= m_patientTable->rowCount() ||
        column < 0 || column >= m_patientTable->columnCount()) return;
    const auto* identifier = m_patientTable->item(row, 0);
    if (!identifier || identifier->text().isEmpty()) return;
    const QString requestedIdentity = identifier->text();
    m_patientTable->selectRow(row);
    // Selection callbacks can change the table or redirect the selection.
    const int selected = selectedPatientRow();
    if (m_isEditMode || selected < 0 ||
        m_patientTable->item(selected, 0)->text() != requestedIdentity) return;
    editSelectedPatient();
}

} // namespace tab
