# MENU-023 — Measurement file operations and reset

Baseline 077bb2ddab057fce27352c1055a5f1064586187e. The CSV importer reset the current session before validating the file, used numeric conversion without checking success and could change the current patient from a file field. The CSV exporter reported success without checking the final write.

Changes: stage and validate the entire statistics-only CSV before changing the view; accept the existing 16-column header and the legacy 14-column variant without time bounds; require consistent selected patient, finite numeric fields, unique repetition identity and the existing 3 x 8 protocol; cap input size. Atomic CSV export with explicit stream flush and commit, no direct-write fallback. Both import formats refuse replacing a nonempty session or changing selected patient; require explicit reset and selection first. Recheck patient and acquisition state after file dialogs. JSON trend refresh only after successful import. Measurement reset uses the shared explicit confirmation helper, rejects nested requests and rechecks session context after the dialog. No clinical algorithm or game changes.

Verification: standalone parser regression with synthetic records; static UI lifecycle guards. Parser validation is structural, not clinical validation; JSON schema validation and full measurement widget acceptance remain separate work. Legacy start/end fields absent in CSV retain their existing zero defaults. Explicit reset is deliberately required before importing over current data. Context7 returned Qt 6 documentation for QSaveFile and QTextStream, not an actual Qt6 build. CI pending.

## Menu plików karty Pomiary

| Polecenie w menu | Kiedy go użyć |
|---|---|
| **Zapisz… → Eksport statystyk do CSV…** | Gdy potrzebujesz tabeli statystyk zakończonych powtórzeń. Wybierasz miejsce pliku. Skrót zapisu karty (`Ctrl+S` na typowej konfiguracji) prowadzi właśnie do CSV, nie do JSON. |
| **Zapisz… → Zapisz sesję w kartotece (JSON)** | Gdy chcesz zachować sesję w wybranej kartotece testowej. Program tworzy nazwę pliku; JSON może zawierać zapisane próbki, których nie ma w tabeli CSV. |
| **Wczytaj… → Wczytaj statystyki CSV…** | Gdy otwierasz wcześniej wyeksportowaną tabelę. Nie odtwarza ona przebiegu próbek. |
| **Wczytaj… → Wczytaj sesję JSON…** | Gdy otwierasz zapis sesji, a nie samą tabelę statystyk. |

**Próba bez urządzenia.** Użyj wyłącznie testowego profilu i wygenerowanych plików przypisanych do fikcyjnej kartoteki. Przy pustej karcie otwórz każde polecenie **Wczytaj…**, a następnie anuluj wybór pliku. Sprawdź, czy karta pozostała pusta i nie zmienił się wybór kartoteki. Następnie wczytaj poprawne testowe dane i, nie resetując karty, spróbuj ponownie użyć każdego polecenia importu. Program powinien odmówić zastąpienia bieżącej sesji. Zapisz potrzebne wyniki przed wykonaniem jawnego resetu.

[Źródło menu i reguł importu](../../src/tab/MeasurementTab.cpp). To instrukcja próby; nie potwierdza jej wykonania w Qt.
