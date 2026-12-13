# MENU-019 — Calibration profile status and read-only details

Baseline f7cc3fd87c5dd37b2b6968659136c08567da0528. The measurement settings exposed RAW/N/kgf but provided no persistent explanation of calibration readiness. The existing profile loader also clears training-engine history, so a generic reload button would not be a presentation-only operation.

Add a concise status label and one read-only details command inside measurement-card settings. Record the path and diagnostic text from the existing loader and update the status after each existing load. Details report the last load, not current disk contents or physical sensor verification. No extra reads, writes, recalibration, change of unit, history clear or session mutation from the details action. Error text is displayed as plain text. The existing validation, loading triggers and conversion are unchanged. Static guard covers the new action and existing unit/loader policy.

Remaining: actual Qt dialog interaction test, physical reference-weight verification, device-identity binding, safe controlled calibration wizard and reload lifecycle (separate task). Qt5 remains build baseline. Context7 reference: https://doc.qt.io/qt-6.5/qmessagebox.html and https://doc.qt.io/qt-6.5/qlabel.html; the documentation returned Qt6.5 rather than requested 5.15. No Qt6 build claim.

## Odczyt statusu w ustawieniach karty Pomiary

- **Profil kalibracji: wczytany** oznacza, że ostatnio odczytany plik przeszedł walidację programu. Nie potwierdza, że plik na dysku nadal wygląda tak samo, że profil pasuje do fizycznego czujnika ani że pomiar jest dokładny.
- **Profil kalibracji: brak poprawnego profilu** oznacza, że program nie ma zweryfikowanego profilu. Komunikat wskazuje dostępność trybu RAW, ale nie zaleca wykonywania pomiarów.

W **Pomiary → Ustawienia karty** otwórz **Szczegóły profilu…**. Sekcja szczegółów okna podaje **Plik** i **Wynik** ostatniej próby wczytania. Przycisk nie przeładowuje profilu ani nie przełącza jednostki.

**Próba bez czujnika:** w profilu testowym, bez rzeczywistych danych, zanotuj status i wybraną jednostkę. Otwórz i zamknij okno szczegółów dwa razy. Tekst powinien nadal opisywać to samo ostatnie wczytanie, a jednostka pozostać bez zmian. Nie zmieniaj pliku kalibracji podczas tej próby.

[Implementacja statusu i szczegółów](../../src/tab/MeasurementTab.cpp). Instrukcję sprawdzono w kodzie; nie wykonywano próby Qt ani weryfikacji czujnika.
