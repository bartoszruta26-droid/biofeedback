# Diagnostyka: brak wartości po kalibracji to nie zero

Próba odbiorowa oparta na `DebugTab.cpp`, sekcjach aktualizacji migawki
i `resetSensorSnapshot()`. Weryfikuje wyłącznie tekst etykiety, bez zmian
w kalibracji, interpretacji czy zapisie danych.

| Stan syntetyczny | Oczekiwany tekst |
| --- | --- |
| Widok początkowy lub po rozłączeniu | `Wartość skalibrowana: ---` |
| Poprawna migawka bez potwierdzonej wartości po kalibracji | `Wartość skalibrowana: brak` |
| Migawka zawiera wartość po kalibracji równą zero | `Wartość skalibrowana: 0.00 N` |
| Migawka zawiera fikcyjną wartość 2,5 N | `Wartość skalibrowana: 2.50 N` |

W próbie pełnej karty najpierw użyj fikcyjnej migawki z wartością,
a potem migawki bez tej wartości. Etykieta nie powinna zachować poprzedniego
wyniku ani pokazać zera. Po wyczyszczeniu widoku ma wrócić znacznik
`---`. Opis dostępności pozostaje taki sam: brak wartości nie oznacza zera.

## Sprawdzone lokalnie

Na izolowanej etykiecie Qt 5.15.15 sprawdzono 4 stany z komunikatami
odczytanymi ze źródła i zgodność podpowiedzi z opisem dostępności.
Kontrpróba wykryła zastąpienie tekstu „brak” napisem „0.00 N”.
Nie uruchamiano pełnej karty, wejścia sprzętowego ani czytnika ekranu.
