# Desktop: jak udokumentować problem z klawiaturą

Użyj pustego profilu testowego. Nie podłączaj czujnika i nie otwieraj
rzeczywistej kartoteki. Nie uruchamiaj pomiaru ani treningu.

| Objaw | Od czego zacząć |
| --- | --- |
| Skrót nie przenosi fokusu albo działa poza właściwą kartą | [Zakres skrótu filtra logów](DIAGNOSTIC_FILTER_MNEMONIC_ACCEPTANCE.md). |
| Czyszczenie pola nie odtwarza widocznych wpisów | [Oddziel czyszczenie wyszukiwania od usuwania logów](DIAGNOSTIC_CLEAR_SEARCH_KEYBOARD_ACCEPTANCE.md). |
| Podobnie nazwane polecenia otwierają niewłaściwe okno | [Rozróżnienie opcji CSV i JSON](MEASUREMENT_SAVE_MENU_KEYBOARD_ACCEPTANCE.md). |
| Strzałki nie przenoszą fokusu między **Aplikacja**, **Widok** i **Pomoc** | [Przejście między menu głównymi](DESKTOP_MENU_HORIZONTAL_KEYBOARD_ACCEPTANCE.md). Zapisz, czy pasek jest w oknie programu, czy należy do pulpitu. |
| **Esc** zamyka menu, ale zmienia kartę, otwiera okno lub przełącza pełny ekran | [Zamknięcie menu bez wykonania polecenia](DESKTOP_MENU_DISMISS_WITHOUT_ACTION_ACCEPTANCE.md). Sprawdź najpierw, czy wybrana pozycja była tylko podświetlona. |
| Tab pomija element w ustawieniach | [Rozróżnij stałą informacyjną od kontrolki](DESKTOP_PROTOCOL_DISPLAY_ACCEPTANCE.md). |

W zgłoszeniu zapisz wersję programu, system i wersję Qt, aktywną kartę,
element z fokusem przed naciśnięciem klawisza oraz fokus i widoczną
reakcję po nim. Podaj dokładny klawisz lub kombinację. Jeśli Tab działa,
ale skrót nie działa, zgłoś te wyniki oddzielnie. Przy próbie z czytnikiem
zapisz odczytaną nazwę kontrolki. Dołączaj wyłącznie wyniki z fikcyjnego profilu.

To punkt wejścia do prób odbioru, nie zapis ich wykonania ani potwierdzenie
działania klawiatury w konkretnym systemie.
