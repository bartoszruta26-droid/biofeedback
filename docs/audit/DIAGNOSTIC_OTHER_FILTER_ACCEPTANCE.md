# Diagnostyka: co obejmuje filtr „Inne”

**Inne** pokazuje wpisy typu `OTHER` oraz wpisy z nierozpoznanym typem. Nie pokazuje rozpoznanych typów, takich jak `INFO` lub `ERROR`. Fraza wyszukiwania nadal zawęża ten wybór. Przełączenie kategorii nie usuwa ukrytych wpisów z dziennika.

## Próba odbiorowa bez urządzeń

W odizolowanej instancji `DebugTab` wyczyść dziennik i filtry. Dodaj cztery fikcyjne wpisy: `PROBA A` (`INFO`), `PROBA B` (`OTHER`), `PROBA C` (`SYNTH-CUSTOM`) i `ODMIENNY` (`ANOTHER`). Duplikaty kategorii ani logi rzeczywiste nie są potrzebne.

| Kategoria | Fraza | Oczekiwane widoczne wpisy | Licznik |
| --- | --- | --- | --- |
| Wszystkie | pusta | A, B, C i ODMIENNY | 4 / 4 |
| Inne | pusta | B, C i ODMIENNY | 3 / 4 |
| Inne | `proba` | B i C | 2 / 4 |
| Informacje | `proba` | A | 1 / 4 |
| Błędy | `proba` | żaden; widok informuje o braku dopasowań | 0 / 4 |

Na koniec wybierz **Wszystkie** i usuń frazę. Licznik ma wrócić do **4 / 4** bez dopisywania wpisów. Nie używaj przycisku **Wyczyść logi** do usunięcia samej frazy: opróżnia on historię.
