# Diagnostyka: czytelność typów wpisów w terminalu Qt

Scenariusz odbioru z fikcyjnymi wpisami. Dla każdej kategorii sprawdź,
czy typ można przeczytać z etykiety w nawiasach kwadratowych, bez
polegania na kolorze. Sprawdź również kategorię spoza listy kolorów:
szary tekst nie powinien ukrywać jej oryginalnej etykiety.

| Typ | Oczekiwana etykieta | Kontrast koloru tekstu do tła `#1e1e1e` |
|---|---|---:|
| ERROR | `[ERROR]` | 6,01:1 |
| CRITICAL | `[CRITICAL]` | 6,01:1 |
| WARNING | `[WARNING]` | 12,10:1 |
| DATA | `[DATA]` | 8,28:1 |
| SERIAL | `[SERIAL]` | 5,65:1 |
| ARDUINO | `[ARDUINO]` | 8,17:1 |
| INFO | `[INFO]` | 9,56:1 |
| OTHER | `[OTHER]` | 9,56:1 |

Na bazie `1a71a7e4ed111461bd3ea7bf48dbb24907d822df` wykonano 8 prób
C++17 z dokładnymi funkcjami `getMessageColor` i `formatMessageType`
oraz atrapami typów Qt. Porównano luminancję sRGB koloru i tła; każda
próba osiągnęła co najmniej przyjęte w niej 4,5:1. Przyciemnienie koloru
ERROR/CRITICAL w kopii testowej obniżyło wynik poniżej progu i wywołało
błąd testu. To pomiar kolorów z kodu, nie próba renderowania aplikacji,
zaznaczenia tekstu, motywu systemowego ani czytnika ekranu.
