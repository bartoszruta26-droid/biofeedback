# TUI: informacja o wyjściu po zmniejszeniu terminala

Próba odbioru warstwy renderowania. Użyj fikcyjnego komunikatu
oczekującego zapisu. Nie uruchamiaj pomiaru ani rzeczywistego zapisu.

| Rozmiar (kolumny × wiersze) | Brak oczekujących danych | Fikcyjna informacja o oczekujących danych |
|---|---|---|
| 72 × 24 | Tylko prośba o powiększenie i instrukcja Q/Esc | Dodatkowo krótka informacja o oczekujących danych |
| 71 × 25 | Tylko prośba o powiększenie i instrukcja Q/Esc | Dodatkowo krótka informacja o oczekujących danych |
| 72 × 25 | Zwykły widok i stopka | Zwykły widok, stopka i pełna fikcyjna informacja |

W małym terminalu nie jest rysowany aktywny moduł. Każdy z sześciu
scenariuszy czyści ekran i odświeża go dokładnie raz. Instrukcja Q/Esc
to wskazówka; próba nie potwierdza działania klawiszy ani zapisu.

Dowód dla 1a71a7e4ed111461bd3ea7bf48dbb24907d822df: 6/6 prób C++17 z dokładną funkcją draw,
modelem TuiModel oraz rejestrującymi atrapami ncurses i widoku modułu.
Kontrpróba wykryła błąd po zastąpieniu alternatywy obu progów
koniunkcją. Bez pełnego terminala, sprzętu i rzeczywistych danych.
