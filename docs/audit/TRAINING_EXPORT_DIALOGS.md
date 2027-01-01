# MENU-022 — Training CSV export and dialog outcomes

Baseline d0528e036a72b92a2b8294e2a0dccf9414ad0dca. The results exporter used a direct file write and closed the device before the QTextStream destructor. The plan exporter reported success unconditionally after close. File dialogs can also execute a nested event loop during which the patient or session state may change.

Changes: QSaveFile for both training exports, no direct-write fallback, explicit flush and stream status followed by commit. Export APIs reject active/paused training before opening files. Recheck patient identity and session state after each file dialog; localized, operation-specific messages distinguish successful committed file exports from errors. Preserve CSV schema and validated repetition metrics; no new game or calibration changes. Extend existing subprocess regression to exercise successful replacement, invalid destination, round-trip plan and paused-session rejection without changing the existing file.

Limitations: no claim of simulated disk-full or commit-time I/O fault coverage; file dialogs and physical display still require acceptance. Existing CSV plan field grammar is unchanged. Context7: https://doc.qt.io/qt-6/qsavefile.html (current documentation served rather than 5.15; Qt5-compatible APIs used). CI pending.

## Plan, wyniki i historia to różne rzeczy

| Polecenie w karcie **Trening** | Co zapisuje |
|---|---|
| **Plan… → Eksportuj plan CSV…** | Konfigurację planu ćwiczeń, nie wyniki wykonania. |
| **Eksport wyników CSV…** | Wyniki treningu do wybranego pliku, nie konfigurację planu. Historia sesji jest zapisywana osobno. |

**Próba na fikcyjnych danych.** W testowym profilu wybierz plan oraz przygotowane fikcyjne wyniki, bez podłączania urządzenia. Po zakończeniu sesji otwórz oba dialogi eksportu po kolei. Najpierw je anuluj: plik w wybranym testowym katalogu nie powinien zostać utworzony. Następnie zapisz plan i wyniki pod dwiema różnymi nazwami. Sprawdź, czy komunikat nazywa właściwy rodzaj pliku, i czy oba pliki da się odczytać. Nie używaj eksportu planu jako kopii wyników ani nie uznawaj eksportu wyników za potwierdzenie zapisu historii.

[Źródło obu poleceń i komunikatów](../../src/tab/TrainingTab.cpp). To scenariusz do wykonania, nie wynik ręcznej próby w Qt.

## Plik z samym nagłówkiem nie przywróci planu

Eksport pustego planu może zapisać CSV z samym nagłówkiem. Oznacza to,
że powstał plik, ale nie zawiera żadnego ćwiczenia do przywrócenia.
Import wymaga co najmniej jednego poprawnego wiersza ćwiczenia.
Plik z samym nagłówkiem nie zastąpi aktualnego planu i nie jest
poleceniem wyczyszczenia listy.

Próba w izolowanym profilu, bez sprzętu i bez uruchamiania treningu:
wyeksportuj pustą listę lub przygotuj kopię fikcyjnego CSV, z której
usuniesz wszystkie wiersze poza nagłówkiem. Następnie otwórz profil
z fikcyjnym planem i wybierz ten plik w dialogu wczytywania. Oczekuj
komunikatu błędu i zachowania planu. W osobnym przebiegu wczytaj
oryginalny niepusty plik kontrolny. Nie używaj rzeczywistych danych.

[Źródło eksportu i importu](../../src/tab/TrainingTab.cpp) potwierdza
różnicę między zapisaniem nagłówka a zaakceptowaniem planu. Nie wykonano
próby w Qt.
