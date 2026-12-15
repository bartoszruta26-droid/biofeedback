# Diagnostyka: równoważne zapisy polskich znaków w filtrze

Na commitcie `2aa3f2793695f8a9d0b6ee4955c161c90172d27a` filtr treści używa dosłownego porównania bez rozróżniania wielkości liter. [Kod karty](../../src/tab/DebugTab.cpp) nie normalizuje postaci Unicode przed porównaniem. Dwa identycznie wyglądające napisy mogą więc dać różny wynik, np. litera „Ż” zapisana jednym znakiem albo jako „Z” i dołączona kropka.

## Przypadki odbioru

W każdym wariancie użyj tylko fikcyjnego wpisu, pustego filtra typu lub opcji **Wszystkie** i podanego zapytania. W poniższej tabeli NFC oznacza zapis złożony, a NFD literę i osobne znaki diakrytyczne tam, gdzie Unicode definiuje taki rozkład.

| Treść po prefiksie „Test:” | Zapytanie | Wynik bez normalizacji |
| --- | --- | --- |
| `ŻÓŁĆ` NFC | `żółć` NFC | dopasowanie |
| `ŻÓŁĆ` NFD | `żółć` NFD | dopasowanie |
| `ŻÓŁĆ` NFC | `żółć` NFD | brak dopasowania |
| `ŻÓŁĆ` NFD | `żółć` NFC | brak dopasowania |
| `ŻÓŁĆ` NFC | `zolc` | brak dopasowania |
| `ZOLC` | `zolc` | dopasowanie |

Zaobserwowano wszystkie sześć przypadków na izolowanym modelu tekstowym Qt 5.15.15 (`QStringListModel`, `MatchContains` bez opcji rozróżniania liter). Dwa dodatkowe porównania obu form po NFC znalazły wpisy. Nie uruchomiono pełnej karty, eksportu ani sprzętu. To opis zachowania i próba odbiorowa, nie zmiana filtra.

Ewentualna normalizacja powinna dotyczyć wyłącznie porównania w filtrze. Wyświetlana treść oraz tekst eksportu mają zachować oryginalny zapis. NFC nie oznacza usuwania polskich znaków.
