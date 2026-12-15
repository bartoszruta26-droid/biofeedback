# Diagnostyka: wyszukiwanie polskiego tekstu wpisu

Użyj izolowanej karty diagnostycznej. Wstaw wyłącznie fikcyjne wpisy: `ŻÓŁĆ-17` (INFO), `żółć-18` (ERROR) i `ZOLC-19` (INFO). Na początku oczyść historię w tej instancji testowej; nie używaj logów użytkownika ani urządzenia.

| Typ | Tekst wyszukiwania | Oczekiwane wpisy |
|---|---|---|
| Wszystkie | `  żółć  ` (po dwie spacje na krańcach) | `ŻÓŁĆ-17`, `żółć-18` |
| Informacje (INFO) | `żółć` | `ŻÓŁĆ-17` |
| Informacje (INFO) | `zolc` | `ZOLC-19` |
| Informacje (INFO) | tylko trzy spacje | `ŻÓŁĆ-17`, `ZOLC-19` |

Wielkość liter nie zmienia dopasowania, ale znaków diakrytycznych nie usuwa się. Spacje na krańcach zapytania są pomijane. Pole tekstowe zawęża kategorię, więc po jego wyczyszczeniu filtr INFO nadal działa. W każdej próbie mianownik licznika pozostaje równy 3.

Ustalenia opierają się na `DebugTab::matchesFilter` i obsłudze `textChanged`. Lokalnie sprawdzono porównanie tekstu w izolowanym modelu Qt, nie pełną kartę Desktop ani działanie z czujnikiem.
