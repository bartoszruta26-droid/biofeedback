# TUI: zaznaczenie menu bez polegania na kolorze

Sprawdź ten sam lokalny TUI w dwóch trybach terminala: standardowym i bez kolorów. Ustaw co najmniej 72 × 25 znaków. Zanotuj emulator i tryb; jednobarwny motyw nie musi oznaczać, że terminal zgłasza brak obsługi kolorów. Nie podłączaj czujnika, nie otwieraj kartoteki i nie uruchamiaj sesji.

1. Na Pulpicie oba znaczniki powinny wskazywać tę samą pozycję. Naciśnij **End**, ale nie Enter: pozycję zaznaczoną ma wskazywać `>`, otwarty moduł nadal `*`. Rozpoznaj oba stany po znakach, nie po jasności ani odwróconych kolorach.
2. Naciśnij **Enter**. Sprawdź, czy oba znaki znowu znajdują się przy otwartym module oraz czy zmienił się tytuł panelu. Wróć przez Home i Enter.
3. Jeżeli po wyłączeniu kolorów nie widać wyróżnienia, ale znaki pozostają czytelne i prawidłowe, odnotuj te dwa wyniki oddzielnie. Brak lub zamiana znaku to problem czytelności stanu, nie tylko różnica motywu.

[Kod TUI](../../src/tui/main.cpp) warunkowo inicjuje kolory, ale generuje tekstowe znaczniki niezależnie od kolorów. To instrukcja do próby w terminalu, nie potwierdzenie jej wykonania.
