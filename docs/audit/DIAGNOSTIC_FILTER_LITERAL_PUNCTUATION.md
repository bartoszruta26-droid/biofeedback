# Diagnostyka: znaki specjalne w filtrze treści

Pole **Szukaj w treści logów** szuka dosłownego fragmentu wiadomości,
nie wyrażenia regularnego. Kropka nie zastępuje innego znaku,
a nawiasy kwadratowe nie tworzą zestawu znaków. Dopasowanie nie
rozróżnia wielkości liter, a spacje na brzegach zapytania są pomijane.
Wybrana kategoria nadal ogranicza widoczne wpisy.
Źródło: [obsługa filtra](../../src/tab/DebugTab.cpp).

## Scenariusz odbioru bez sprzętu

Wprowadź trzy sztuczne komunikaty jednej kategorii: `Kanał A.B`,
`Kanał AxB` oraz `Próba [OK]`. Wybierz tę kategorię.

| Fraza | Oczekiwany widok |
| --- | --- |
| `a.b` | Tylko `Kanał A.B`; nie `Kanał AxB`. |
| `[ok]` | Tylko `Próba [OK]`. |
| `[` | Tylko `Próba [OK]`; sam nawias jest zwykłym znakiem. |
| Puste pole | Wszystkie trzy wpisy; wybrana kategoria pozostaje. |

## Zakres wykonanej weryfikacji

Sprawdzono w lokalnym modelu Qt z dosłownym dopasowaniem bez rozróżniania
wielkości liter: trzy niepuste zapytania i puste pole dały oczekiwane
wyniki. Kontrpróba z interpretacją wyrażeń regularnych wykazała różnicę
dla kropki i pojedynczego nawiasu. Pełna karta Diagnostyka i obsługa
kategorii w tym scenariuszu nie były uruchamiane. Nie użyto czujnika,
rzeczywistych logów ani danych pacjentów.
