# Pomiary: jak odróżnić starszy CSV od uszkodzonego nagłówka

Użyj lokalnego profilu, pustej karty **Pomiary** i fikcyjnego wpisu
`synthetic-chart`. Nie podłączaj czujnika i nie używaj rzeczywistych danych.
To próba odczytu pliku statystyk, nie odtwarzania przebiegu próbek.

| Plik testowy | Oczekiwany wynik |
| --- | --- |
| Aktualny nagłówek i wiersz po 16 pól, z `StartTime_s` i `EndTime_s` po `Duration_s`. | Import zachowuje obie wartości; kolejne statystyki nadal trafiają do właściwych kolumn. |
| Starszy nagłówek i wiersz po 14 pól, bez obu pól czasu. | Import jest obsługiwany. Zera w polach czasu są wartościami domyślnymi importera, nie informacją z pliku. |
| Nagłówek z 16 polami i wiersz z 14 polami albo nagłówek z usuniętą tylko jedną kolumną czasu. | Import jest odrzucony. Karta pozostaje w stanie sprzed próby; wybór fikcyjnego wpisu nie powinien się zmienić. |

W każdym przypadku pozostaw pozostałe kolumny w oryginalnej kolejności.
Nie dopisuj zer do starego pliku tylko po to, aby nadawał się do importu.
Do następnej udanej próby użyj nowej, pustej sesji testowej zamiast
nadpisywania wyników poprzedniej.

Zobacz [definicję nagłówka i walidację](../../include/tab/MeasurementCsv.hpp)
oraz [regresję z fikcyjnymi wierszami](../../tests/measurement_csv_regression.cpp).
Oczekiwania wynikają ze źródeł; ten opis nie potwierdza próby w Qt.
