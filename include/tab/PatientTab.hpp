#ifndef TAB_PATIENTTAB_HPP
#define TAB_PATIENTTAB_HPP

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QTextEdit>
#include <QPushButton>
#include <QToolButton>
#include <QAction>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QDateEdit>
#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QScrollArea>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>

namespace tab {

/**
 * @class PatientTab
 * @brief Widget zakładki do zarządzania danymi pacjentów
 * 
 * PatientTab zapewnia interfejs do:
 * - Dodawania nowych pacjentów
 * - Edycji istniejących danych pacjentów
 * - Przeglądania listy pacjentów w tabeli
 * - Usuwania pacjentów z bazy
 * - Eksportu/importu danych pacjentów
 */
class PatientTab : public QWidget
{
    Q_OBJECT

public:
    explicit PatientTab(QWidget *parent = nullptr);
    ~PatientTab() override;

    /**
     * @brief Dodaje nowego pacjenta do tabeli
     * @param pesel Numer PESEL pacjenta
     * @param firstName Imię pacjenta
     * @param lastName Nazwisko pacjenta
     * @param birthDate Data urodzenia
     * @param gender Płeć pacjenta
     */
    void addPatient(const QString& pesel, const QString& firstName, 
                   const QString& lastName, const QDate& birthDate, 
                   const QString& gender, const QString& notes = QString());

    /**
     * @brief Pobiera liczbę pacjentów
     * @return Liczba pacjentów w tabeli
     */
    int patientCount() const;

    /**
     * @brief Czyści wszystkie dane pacjentów
     */
    void clearAllPatients();
    void setPatientIcfAssessment(const QString& pesel, const QJsonObject& assessment, const QJsonArray& history = QJsonArray());

    /**
     * @brief Eksportuje dane pacjentów do pliku CSV
     * @param filename Ścieżka do pliku wyjściowego
     * @return true jeśli eksport powiódł się
     */
    bool exportToCSV(const QString& filename);

    /**
     * @brief Importuje dane pacjentów z pliku CSV
     * @param filename Ścieżka do pliku wejściowego
     * @return true jeśli import powiódł się
     */
    bool importFromCSV(const QString& filename);

signals:
    /**
     * @brief Sygnał emitowany gdy dodano nowego pacjenta
     * @param pesel Numer PESEL
     * @param firstName Imię
     * @param lastName Nazwisko
     */
    void patientAdded(const QString& pesel, const QString& firstName, const QString& lastName);

    /**
     * @brief Sygnał emitowany gdy usunięto pacjenta
     * @param row Wiersz usuniętego pacjenta
     */
    void patientRemoved(int row);

    /**
     * @brief Sygnał emitowany gdy zaktualizowano dane pacjenta
     * @param row Wiersz zaktualizowanego pacjenta
     */
    void patientUpdated(int row);
    void patientRecordChanged(const QString& pesel, const QString& firstName,
                              const QString& lastName, const QDate& birthDate,
                              const QString& gender, const QString& notes);
    void patientRecordDeleted(const QString& pesel);
    void patientIcfAssessmentChanged(const QString& pesel, const QJsonObject& assessment);

    /**
     * @brief Sygnał emitowany gdy wybrano pacjenta z tabeli
     * @param pesel Numer PESEL wybranego pacjenta
     * @param firstName Imię wybranego pacjenta
     * @param lastName Nazwisko wybranego pacjenta
     */
    void patientSelected(const QString& pesel, const QString& firstName, const QString& lastName);
    
    /**
     * @brief Sygnał emitowany gdy zmieniono aktualnie załadowanego pacjenta
     * @param pesel Numer PESEL pacjenta
     * @param patientDataPath Ścieżka do danych pacjenta
     */
    void currentPatientChanged(const QString& pesel, const QString& patientDataPath);

public:
    /**
     * @brief Pobiera aktualnie załadowanego pacjenta PESEL
     * @return PESEL aktualnego pacjenta lub pusty jeśli brak
     */
    QString getCurrentPatientPesel() const { return m_currentPatientPesel; }
    
    /**
     * @brief Pobiera ścieżkę do danych aktualnego pacjenta
     * @return Ścieżka do katalogu z danymi pacjenta
     */
    QString getCurrentPatientDataPath() const { return m_currentPatientDataPath; }

public slots:
    /**
     * @brief Otwiera dialog dodawania nowego pacjenta
     */
    void openAddPatientDialog();

    /**
     * @brief Otwiera dialog edycji wybranego pacjenta
     */
    void editSelectedPatient();

    /**
     * @brief Usuwa wybranego pacjenta
     */
    void deleteSelectedPatient();

    /**
     * @brief Eksportuje dane pacjentów do pliku
     */
    void exportPatients();

    /**
     * @brief Importuje dane pacjentów z pliku
     */
    void importPatients();

    /**
     * @brief Czyści widok tabeli
     */
    void clearTable();

private slots:
    void onSelectionChanged();
    void findNextPatient();
    void findPreviousPatient();
    void onTableRowDoubleClicked(int row, int column);
    void openIcfAssessmentDialog();
    void openIcfAssessmentHistoryDialog();

private:
    void findPatientInDirection(bool forward);
    void setupUI();
    void setupPatientForm();
    void setupPatientTable();
    void setupButtons();
    void createConnections();
    
    void fillGenderCombo(QComboBox* combo);
    bool validatePesel(const QString& pesel);
    int findPatientByPesel(const QString& pesel);
    int selectedPatientRow() const;
    void updateActionAvailability();
    void resetPatientForm();
    void writePatientRow(int row, const QString& pesel, const QString& firstName,
                         const QString& lastName, const QDate& birthDate,
                         const QString& gender, const QString& notes);

    // Główne widgety
    QWidget* m_centralWidget;
    QVBoxLayout* m_mainLayout;
    
    // Sekcja formularza
    QGroupBox* m_formGroup;
    QFormLayout* m_formLayout;
    
    QLineEdit* m_peselEdit;
    QLineEdit* m_firstNameEdit;
    QLineEdit* m_lastNameEdit;
    QDateEdit* m_birthDateEdit;
    QCheckBox* m_birthDateUnknown{nullptr};
    QComboBox* m_genderCombo;
    QTextEdit* m_notesEdit;
    
    // Przyciski operacji na formularzu
    QHBoxLayout* m_formButtonsLayout;
    QPushButton* m_addButton;
    QPushButton* m_editButton;
    QPushButton* m_deleteButton;
    QPushButton* m_clearButton;
    QToolButton* m_icfMenuButton;
    
    // Tabela pacjentów
    QGroupBox* m_tableGroup;
    QTableWidget* m_patientTable;
    QLineEdit* m_searchEdit{nullptr};
    QPushButton* m_findNextButton{nullptr};
    QPushButton* m_findPreviousButton{nullptr};
    QLabel* m_searchStatus{nullptr};
    
    // Przyciski akcji
    QHBoxLayout* m_actionButtonsLayout;
    QToolButton* m_fileMenuButton;
    QAction* m_exportAction;
    
    // Stan
    QString m_editPesel;
    bool m_isEditMode;
    bool m_deleteConfirmationActive{false};
    
    // Aktualnie załadowany pacjent
    QString m_currentPatientPesel;
    QString m_currentPatientDataPath;
    // GUI-thread generation, invalidated by a nested selection notification.
    quint64 m_selectionRevision{0};
    QHash<QString, QJsonObject> m_icfAssessments;
    QHash<QString, QJsonArray> m_icfAssessmentHistories;
};

} // namespace tab

#endif // TAB_PATIENTTAB_HPP
