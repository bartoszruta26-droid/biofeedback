# Pomiary: gdzie trafia zapis CSV i JSON

| Polecenie w karcie Pomiary | Gdzie szukać wyniku |
|---|---|
| Eksport statystyk **CSV** | Aplikacja otwiera okno wyboru pliku i podpowiada nazwę `sesja_pomiarowa.csv`. Użytkownik wybiera położenie. Po anulowaniu aplikacja nie zapisuje pliku. |
| Zapis sesji **JSON** | Nie ma okna wyboru miejsca zapisu. Program wyznacza katalog bieżącej kartoteki w swoim katalogu danych oraz nazwę `pomiar_<data i czas>_sesja<numer>.json`. Brak okna nie potwierdza, że zapis nastąpił. Potwierdzeniem jest plik w oczekiwanym katalogu. |

### Próba tylko na danych fikcyjnych

Użyj pustego profilu testowego i wczytanej syntetycznej sesji poleceniem testowym, bez czujnika i bez rzeczywistej kartoteki. Nie sprawdzaj w ten sposób sesji klinicznej.

1. Dla CSV wybierz nową ścieżkę w tymczasowym katalogu i sprawdź obecność pliku dokładnie tam.
2. Dla JSON zanotuj zawartość katalogu fikcyjnej kartoteki przed wywołaniem, wybierz zapis i sprawdź, czy pod tą kartoteką powstał nowy plik. Jeśli próbka testowa nie spełnia warunków zapisu lub brakuje identyfikatora testowego, odnotuj to oddzielnie. Nie interpretuj samego braku dialogu jako awarii ani sukcesu.
3. Nie przenoś wyników testu do rzeczywistej kartoteki; usuń tymczasowe dane po zakończeniu.

[Procedury zapisu](../../src/tab/MeasurementTab.cpp) używają odrębnych ścieżek. Weryfikacja dokumentu w źródle nie oznacza uruchomienia aplikacji ani próby zapisu na dysk.
