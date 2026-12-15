# Diagnostyka: skróty poziomów trafiają do „Inne”

Na `66359958e22497937d95fc0c10818ad7ab6b6ded` menedżer rozpoznaje skrócone poziomy, ale zachowuje oryginalny identyfikator typu. Filtr karty porównuje właśnie ten identyfikator z wartościami listy, a nie rozpoznany poziom. Dlatego wpis może mieć poziom błędu, ale nie pojawić się w kategorii **Błędy**. Nie świadczy to o usunięciu wpisu.

| Fikcyjny typ wpisu | Poziom rozpoznany przez menedżera | Kategoria używana przez kartę |
| --- | --- | --- |
| `WARN` | `WARNING` | Inne |
| `ERR` | `ERROR` | Inne |
| `CRIT`, `FATAL` | `CRITICAL` | Inne |
| `WARNING`, `ERROR`, `CRITICAL` | bez zmiany | dedykowana kategoria |

Przy pustym filtrze treści wszystkie siedem wariantów przechodzi w kategorii **Wszystkie**. Aby znaleźć skrót w obecnej wersji, wybierz **Wszystkie** lub **Inne**, a potem wyszukaj fragment samej treści. Nie trzeba czyścić historii.

Sprawdzono cztery skróty i trzy przypadki kontrolne we fragmencie C++17: wykonano dokładne ciała źródłowe metod konwersji typu i dopasowania kategorii, z lokalnymi atrapami ciągu i listy wyboru. Nie uruchomiono pełnej karty Qt, urządzenia ani zapisu logów. Żadna reguła filtrowania nie została zmieniona.

Przed ewentualną poprawką odtworzyć wynik w pełnej karcie Qt na fikcyjnych wpisach. Docelowy test powinien oddzielić kategorię używaną do filtrowania od oryginalnego tekstu widocznego w dzienniku i eksporcie, oraz zachować obsługę rzeczywiście nieznanych typów.

Źródła: [konwersja typu](../../src/core/DebugManager.cpp), [dopasowanie kategorii](../../src/tab/DebugTab.cpp).
