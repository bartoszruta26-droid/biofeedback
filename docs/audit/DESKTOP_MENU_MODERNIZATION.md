# Desktop menu and interaction modernization — audit 2026-12-10

Baseline: `a2bc9388180f163b19e0e5d5875c3f2235387f19`. Scope: Qt desktop only; no new games or changes to sensor algorithms. Existing Qt5 is the verified build baseline; Qt6 compatibility is a separate acceptance task. This is a scoped source audit and initial repair, not proof that every widget has been exercised at runtime.

## Navigation rules

* Application menu: only program-wide settings, exit, fullscreen, and about. Operational commands belong to their card.
* One action owner. Reuse an existing slot rather than copy its implementation. Keyboard shortcuts are deliberate alternatives, scoped to the owning card; no global Delete reset.
* Keep Start/Stop and other session controls visible. Put secondary file formats in small menus, card presentation preferences in card settings, and global appearance in program settings.
* Keep current 89:11 measurement/training workspace contract. Do not change calibration, force limits, sampling, or clinical interpretation merely for appearance.
* Preserve fail-closed session state, explicit confirmations for destructive UI operations, accessible labels, keyboard focus, contrast and disabled states.

## Próba skrótu zapisu: tylko karta Pomiary

Użyj profilu testowego bez czujnika, aktywnej sesji ani rzeczywistych kartotek. Odczytaj kombinację zapisu z menu **Pomiary → Zapisz… → Eksport statystyk do CSV…** (na typowym układzie `Ctrl+S`).

1. Zamknij menu, ustaw fokus na zwykłej kontrolce karty **Pomiary**, a następnie użyj odczytanego skrótu. Oczekiwany wynik to jedno okno **Eksport statystyk pomiaru** z filtrem CSV, nie zapis sesji JSON.
2. Anuluj wybór pliku. Sprawdź, że w pustym katalogu testowym nadal nie ma pliku. Zapisz, gdzie wrócił fokus; nie zakładaj wyniku przed próbą.
3. Przejdź klawiaturą do innej karty, np. **Konspekty**, i ustaw fokus w jej wnętrzu. Ten sam skrót nie może otworzyć okna eksportu pomiarów. Wróć do **Pomiarów** i ponów próbę, aby wykluczyć, że skrót został trwale wyłączony.

[Kod karty](../../src/tab/MeasurementTab.cpp) przypisuje skrót do akcji CSV, tylko gdy fokus jest w karcie lub jej kontrolce. To oczekiwane zachowanie na podstawie kodu, nie wynik ręcznej próby Qt.

## Findings and disposition

| ID | Source baseline | Observation | Initial disposition |
|---|---|---|---|
| MENU-001 | MainWindow.cpp setupMenuBar/showSettingsDialog | Two settings commands open identical dialog | One application preferences command |
| MENU-002 | MainWindow.cpp exportData; MeasurementTab.cpp onSaveData/onSaveMeasurementJSON | CSV menu called JSON save | Remove duplicate global command; card CSV action routes to actual CSV handler, scoped Ctrl+S |
| MENU-003 | MainWindow.cpp clearGraph; MeasurementTab.cpp resetSession | “Clear graph” stopped and reset session; global Delete unsafe | Remove global action; operator reset guarded and explicit |
| MENU-004 | MainWindow.cpp clearDebugTerminal; DebugTab.cpp clearTerminal | Old terminal pointer never populated; global clear did nothing | Canonical DebugTab clear; remove duplicate global action |
| MENU-005 | MainWindow.cpp startDataCollection/stopDataCollection; Application.cpp setupConnections | UI state set before real start and duplicated request/notification loop; RAW display overwritten without flag | MainWindow reads actual lifecycle, local Start/Stop only, one force display path |
| MENU-006 | MainWindow.cpp showSettingsDialog/loadSettings/saveSettings; Application.cpp samplingRateChanged | Sampling callback empty, duration not connected, unit setting only stored, cancel/close could persist unaccepted spin values | Remove nonfunctional global controls, actual persisted navigation density; card controls unchanged |
| MENU-007 | PatientTab.cpp setupButtons/createConnections | Refresh callback is empty | Remove placeholder; future transactional repository refresh is separate |
| MENU-008 | OutlineTab.cpp game selection/setup/createConnections | Enabled Configure button has no clicked handler | Remove placeholder; preserve game selection and parameters |
| MENU-009 | MeasurementTab.cpp control setup/importFromCSV | Four format buttons crowd controls; CSV import could reset active session | Two format menus; guard active acquisition, retain CSV/JSON semantics |
| MENU-010 | MainWindow.cpp constructor/createConnections/onUpdateTimerTimeout | 100 ms timer performs no meaningful work | Remove no-op timer |
| MENU-011 | MeasurementTab.cpp unit selector/RAW toggle/trends | Overlapping unit controls, inconsistent availability after reset/load | Review separately; retain existing calibration and imported data rules |
| MENU-012 | MainWindow.cpp setupTabs/closeEvent | Dashboard status overwritten by preview samples; close checked parallel flag only | Separate latest force from active status; close checks actual active/paused sessions |

## Inventory and next acceptance gates

| Surface | Source-inspected controls | Follow-up |
|---|---|---|
| Dashboard | Patient/measurement/game navigation, scan ports, connect/disconnect | Test tab availability during active session, port disappearance and keyboard |
| Patients | Add/edit/delete, clear form, ICF/new/history and CSV import/export. The legacy refresh placeholder was removed (MENU-007). | The [offscreen regression](../../tests/patient_card_menu_regression.cpp) covers selection, empty-state controls and edit cancellation. Durable writes, transactional refresh and permissions still require separate verification. |
| Measurements | Start/stop, single sample, reset, four file formats, RAW/SI, unit selector, trends | One unit selector without data mutation during capture; card settings; staged CSV import; actual dialog and file tests |
| Outlines | Load outline, video, game selection, session Start/Stop/Pause/Previous/Next, clinical episode/assessment/goal/observation/report, graph actions | Separate treatment workflow actions from plan/configuration; audit actual session enablement and unsupported media |
| Games/training | Add/remove exercise, start/stop/pause, save results, load/export plan, open game | Move file actions to plan menu; distinguish training settings from history and preview |
| History | Save session in history | Check overlap with training results; preserve independent archive semantics |
| Diagnostics | Clear/export logs, filters, autoscroll, port status | Keep operational diagnostics in card; consider advanced access from global menu |

Next sequence: (1) run exact-head CI and actual widget smoke tests; (2) audit one canonical unit/presentation control and migrate secondary settings; (3) patient/outline/training state matrices and context menu grouping; (4) accessibility, keyboard traversal, small and high-DPI window testing; (5) separate Qt6 CMake dependency and CI compatibility audit. No change to global Qt version or hardware behavior without tests.

Acceptance: every visible command has a real route, disabled state reflects actual prerequisites, no duplicate execution, cancellation leaves data untouched, destructive actions require explicit confirmation, labels match results, program-wide preferences persist only when applied. Static regression checks are added to desktop_presentation_regression; manual/offscreen button execution, actual CSV/JSON round-trips and Qt6 builds remain unverified until separately executed.

## MENU-011 follow-up — single measurement unit setting

One selector RAW (ADC), N, kgf replaces RAW/SI toggle plus the separate selector. Unit and trend controls are grouped under card settings. Unit changes are allowed only before data exist and outside acquisition, including manual capture and imported statistics. The previous conversion loop rewrote cached recorded sample values and calibration metadata when choosing a display unit; the new control does not rewrite recorded data. Imported sample view synchronizes the selector with the displayed unit. N/kgf require the existing validated calibration profile. Reset is explicit and guarded by MENU-003. Runtime hardware and file round-trip acceptance remains pending; static regression is extended. A separate display-only N/kgf selector for archived calibrated records may be considered later without changing archive values.

## Próba ręczna menu Desktop: klawiatura i anulowanie ustawień

Użyj testowej instancji Desktop bez czujnika, aktywnej sesji i rzeczywistych kartotek. Zapisz użyty system, wersję Qt i rozmiar okna. Nie zmieniaj parametrów urządzeń ani pomiarów.

1. Otwórz menu aplikacji klawiaturą i przejdź strzałkami do ustawień. Sprawdź, czy zaznaczenie jest widoczne, a Enter otwiera jedno okno ustawień. Skrót preferencji zależy od platformy: odczytaj go z menu, zamiast zakładać stałą kombinację.
2. W oknie ustawień przejdź Tabem do gęstości i motywu nawigacji. Wybierz inne wartości i zamknij okno przez Anuluj. Ponownie otwórz ustawienia: zapisane wartości powinny pozostać bez zmian.
3. Wybierz inny motyw i gęstość, zatwierdź, otwórz menu ponownie i sprawdź widoczność zaznaczenia. Sprawdź obie kombinacje jasny/ciemny i przywróć ustawienia wejściowe. Zacznij w zwykłym oknie. Naciśnij F11, sprawdź zaznaczenie w menu **Widok → Pełny ekran**, zamknij menu i naciśnij F11 ponownie. Program żąda wtedy powrotu do zwykłego okna (`showNormal()`), a znacznik ma się odznaczyć. Nie zakładaj przywrócenia wcześniejszej maksymalizacji. Zobacz [osobny scenariusz pełnego ekranu](DESKTOP_FULLSCREEN_KEYBOARD_ACCEPTANCE.md).

Ten scenariusz nie zastępuje testu logowania, obsługi urządzenia ani sesji pomiarowej. Odhacz go dopiero po rzeczywistym wykonaniu w oknie Qt.
