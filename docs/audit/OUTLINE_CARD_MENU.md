# Outline card menu modernization — MENU-015

## Próba otwierania lokalnego filmu

W karcie **Konspekty** wczytaj testowy JSON z fikcyjnymi ćwiczeniami: jedno bez `videoPath`, drugie z bezwzględną ścieżką do krótkiego, lokalnego filmu testowego. Nie używaj kartoteki ani czujnika.

1. Wybierz ćwiczenie bez filmu. Przycisk **Otwórz film…** powinien być nieaktywny. Wybierz ćwiczenie z dostępnym plikiem: przycisk ma stać się aktywny, a kliknięcie przekazać plik do systemowego odtwarzacza.
2. Gdy przycisk jest aktywny, przenieś syntetyczny plik do innego folderu, nie zmieniając wybranego ćwiczenia. Kliknij **Otwórz film…**. Jeśli przycisk nadal jest aktywny przed kliknięciem, aplikacja powinna wykryć brak pliku, wyświetlić **Brak wideo** i dezaktywować przycisk.
3. Zanotuj osobno przekazanie pliku do odtwarzacza oraz to, czy odtwarzacz rzeczywiście odtworzył film. Jeśli system odmówi otwarcia mimo dostępnego pliku, oczekiwany komunikat to **Nie można otworzyć pliku wideo.**

Scenariusz sprawdzony w [kodzie karty](../../src/tab/OutlineTab.cpp), bez próby Qt i odtwarzania.

Baseline 0c300eafcc156403c63606a97ac29deea7ce5e0f. Session Start/Stop/Pause/Previous/Next were hidden behind a settings tab. Graph presentation controls crowded the graph toolbar; the video command could be enabled with no readable file. Clear erased the buffered trace immediately, and the CSV export read the live graph after a modal file dialog.

Changes: permanent session control strip above the workspace; graph range, scale and grid/value controls in a dedicated settings tab; only export and clear remain near the graph. Guard clear during active outline sessions and require confirmation, with a second context check after the dialog. Export a fixed snapshot using atomic file replacement and clear labels; reject unavailable local videos and use absolute local paths. Fix the manual scale boundary when minimum reaches the maximum spin-box bound. Actual widget regression exercises the visible control strip, time range and scale, empty video availability and Start/Pause/Resume/finish state changes. No change to clinical protocol, patient repository or game implementation.

Remaining: runtime confirmation/export dialogs, video launch on real platforms, clinical-session context boundaries, graph buffer provenance, accessible visual testing and full Qt6 acceptance.

## Próba dwóch pasków zakładek klawiaturą i czytnikiem

Otwórz **Konspekty** w testowym profilu Desktop. Nie ładuj kartoteki i nie uruchamiaj sesji ani urządzenia.

| Pasek | Zakładki i obserwacja |
|---|---|
| **Ustawienia karty konspektu** | Przejdź klawiszem **Tab** do paska. Testuj strzałki na pasku: powinny przełączać **Konspekt**, **Gra** i **Wykres**. Zanotuj, czy czytnik rozróżnia nazwę paska i aktualną zakładkę. |
| **Analiza przebiegów konspektu** | Przejdź klawiszem **Tab** do drugiego paska. Sprawdź przełączanie między **Analiza i porównanie** a **Informacje**. Sprawdź, czy czytnik nie ogłasza tego paska jako ustawień. |

Wróć przez **Shift+Tab** i sprawdź, czy fokus pozostaje widoczny, a strzałki nie zmieniają zakładki w drugim pasku. Zapisz system, wersję Qt i czytnik. Jeśli czytnik nie ogłasza nazwy paska, zanotuj dokładnie, co odczytuje; sama obecność nazwy w kodzie nie wystarcza do zaliczenia próby.

[Implementacja pasków i ich nazw](../../src/tab/OutlineTab.cpp). Instrukcję sprawdzono w kodzie, bez wykonania próby w Qt lub czytniku.
