# Diagnostyka: zmiana limitu przy włączonym filtrze

Cel: po zmniejszeniu limitu licznik ma rozróżniać widoczne wpisy od
wszystkich zachowanych. Usunięcie tylko wpisów ukrytych nie przebudowuje
widocznego dokumentu.

## Próby odbioru na syntetycznych wpisach

Wprowadź wpisy w podanej kolejności w izolowanym środowisku testowym,
bez podłączonego urządzenia. „Pasuje” oznacza spełnienie aktywnego filtra.
Zmień maksymalną liczbę wierszy przez uchwyt testowy DebugTab::setMaxLines.

| Wpisy przed zmianą | Nowy limit | Oczekiwany wynik |
|---|---:|---|
| Ukryty, ukryty, pasuje A, pasuje B | 2 | Widoczne 2 / 2; nadal A, B w tej kolejności; bez przebudowy |
| Pasuje A, ukryty, pasuje B, pasuje C | 2 | Widoczne 2 / 2; tylko B, C; jedna przebudowa |
| Pasuje A, ukryty | 1 | Widoczne 0 / 1; eksport wyłączony; wskazówka „Żaden wpis nie pasuje do filtrów.” |
| Pasuje A, ukryty | 99 | Widoczne 1 / 2; kolejność i dokument bez zmian |
| Pasuje A, pasuje B | 0 | Limit ograniczony do 1; widoczne 1 / 1, tylko B |
| Pusta kolejka | 20 000 | Limit ograniczony do 10 000; kolejka pozostaje pusta |

Dowód dla 2aa3f2793695f8a9d0b6ee4955c161c90172d27a: 6/6 prób uruchomionych w C++17 z dokładną
funkcją setMaxLines ze źródła i atrapami kolejki, filtra oraz odświeżania.
Kontrpróba z wyłączoną przebudową nie przechodzi po usunięciu widocznego
wpisu. Komunikat i dostępność eksportu wynikają z odczytu updateLogControls;
nie były sprawdzane na pełnym widżecie Qt. Bez sprzętu i rzeczywistych logów.
