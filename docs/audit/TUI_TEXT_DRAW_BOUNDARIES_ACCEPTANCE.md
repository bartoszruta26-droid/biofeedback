# TUI: tekst nie przenosi kursora poza wyznaczony prostokąt

Próba odbioru warstwy renderowania: terminal 4 wiersze × 8 kolumn;
współrzędne liczone od zera. Wywołania wykonuj wyłącznie na danych
syntetycznych. Zapisuj tekst przekazywany do terminala, nie tekst źródłowy.

| Wejście | Oczekiwany rezultat |
|---|---|
| A, tabulator, B, LF, C, CR, D; limit 7 | Jedno wywołanie z tekstem `A B C D` |
| Ł, ESC, X, z; start w kolumnie 5, limit 8 | Jedno wywołanie z tekstem `Ł X`; ESC jest spacją |
| Tekst `abcz`, start w kolumnie 6 | `ab`; limit okna ma pierwszeństwo |
| Tekst `abcz`, start w kolumnie 1, jawny limit 2 | `ab`; limit wywołania ma pierwszeństwo |
| Jawny limit 0, ujemny wiersz lub kolumna, wiersz 4 lub kolumna 8 | Brak wywołania funkcji terminala |
| `Ła` przy ostatniej kolumnie, domyślny limit, UTF-8 | Pełne `Ł` bez obcięcia jego bajtów |

Dowód dla 2aa3f2793695f8a9d0b6ee4955c161c90172d27a: 10/10 prób C++17 w C.UTF-8 na
dokładnych funkcjach drawText i prefixBytesForColumns, z oryginalnym
singleLineText i atrapą mvaddnstr. Kontrpróba: pominięcie singleLineText
powoduje błąd oczekiwanego tekstu. Nie uruchomiono pełnego TUI ani
nie testowano terminali o innych ustawieniach kodowania.
