# Menu Desktop: identyfikatory do prób automatycznych

W pustym profilu testowym, bez sprzętu i danych rzeczywistych, rozpoznawaj akcje po `objectName`, nie po przetłumaczonym tekście. W próbie Qt wyszukaj po jednym obiekcie `QAction` na identyfikator w głównym oknie. Osobno sprawdź, czy użytkownik może znaleźć te akcje w swoim języku i odczytać skróty w menu.

| Akcja | Identyfikator | Powiązanie w kodzie |
|---|---|---|
| Aplikacja → Ustawienia programu | `applicationPreferences` | `Preferences` → `showSettingsDialog` |
| Aplikacja → Zakończ | `applicationQuit` | `Quit` → `close` |
| Widok → Pełny ekran | `applicationFullscreen` | F11 → przełączenie stanu pełnego ekranu |
| Pomoc → O aplikacji | `applicationAbout` | `HelpContents` → `showAbout` |

Bezpośrednie wywołanie akcji w teście obejmuje jej obsługę, ale nie dowodzi odbioru klawiszy, poprawnego narysowania menu ani przywrócenia fokusu. Dla **Zakończ** użyj oddzielnej instancji testowej i nie interpretuj sygnału akcji jako potwierdzenia zamknięcia okna.

Mapa odpowiada [kodowi](../../src/gui/MainWindow.cpp). [Istniejąca regresja statyczna](../../tests/desktop_presentation_regression.py) chroni identyfikatory; ten dokument nie wprowadza nowego testu Qt ani nie potwierdza wykonania próby w oknie.
