# TUI: główny Enter i Enter numeryczny

Ta próba sprawdza zgodność klawiszy zatwierdzania, a nie kolejność modułów
ani gotowość pomiaru. Użyj terminala co najmniej 72 × 25 oraz izolowanej
instancji z atrapą API i pustym profilem testowym. Bez sprzętu i bez pomiaru.

1. Przy otwartym **Pulpicie** zaznacz **Ustawienia** klawiszem End. Nie
   otwieraj jeszcze modułu. Upewnij się, że panel nadal pokazuje **Pulpit**.
2. Na głównej klawiaturze naciśnij Enter. Panel ma przejść do **Ustawień**.
3. Powtórz próbę od otwartego **Pulpitu**, naciskając tym razem Enter na
   klawiaturze numerycznej. Oczekiwany wynik jest ten sam.
4. Wyniki zapisz osobno wraz z nazwą terminala i wartością `TERM`. Jeśli
   klawiatura nie ma osobnego numerycznego Entera, odnotuj „nie sprawdzono”.
   Jeżeli oba działają, nie zakładaj, że terminal przesłał dla nich różne kody.

W izolowanym teście wejścia na granicy `getch()` sprawdź oddzielnie
`KEY_ENTER`, LF (10) i CR (13). Dla każdego przypadku ustaw różne wartości
`selected` i `active` przed próbą: po klawiszu `active` ma być równe
`selected`, a samo `selected` ma pozostać bez zmian. To sprawdza obsługę
trzech wariantów po zdekodowaniu klawisza, nie mapowanie konkretnego terminala.
Sprawdź zachowanie w [kodzie TUI](../../src/tui/main.cpp); dokumentacja
[sterowania TUI](../TUI_DESIGN.md#4-sterowanie) opisuje nawigację ogólną.
