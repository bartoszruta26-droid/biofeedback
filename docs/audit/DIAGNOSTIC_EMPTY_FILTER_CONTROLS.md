# Diagnostyka: pusta historia a pusty wynik filtra

Próba odbioru z fikcyjnymi wpisami, bez urządzeń i bez otwierania
rzeczywistych logów. Sprawdź licznik i dostępność działań po każdej zmianie.

| Stan | Licznik | Wyczyść | Eksport | Komunikat pustego widoku |
|---|---|---|---|---|
| Pusta historia | Widoczne: 0 / 0 | Wyłączone | Wyłączony | Brak wpisów diagnostycznych. |
| Dwa wpisy, żaden nie pasuje | Widoczne: 0 / 2 | Włączone | Wyłączony | Żaden wpis nie pasuje do filtrów. |
| Jeden z dwóch wpisów pasuje | Widoczne: 1 / 2 | Włączone | Włączony | Nie dotyczy |
| Historia ponownie pusta | Widoczne: 0 / 0 | Wyłączone | Wyłączony | Brak wpisów diagnostycznych. |

Ponowne odświeżenie identycznego pustego wyniku nie ustawia ponownie
komunikatu. Przy wyłączonym automatycznym przewijaniu nie zmienia się
pozycja paska; po włączeniu następuje przewinięcie na koniec.

Dowód: 1a71a7e4ed111461bd3ea7bf48dbb24907d822df, sześć prób C++17 z dokładną funkcją
updateLogControls oraz atrapami elementów interfejsu. Kontrpróba wykryła
włączenie eksportu dla zachowanych, ale całkowicie ukrytych wpisów.
Renderowanie i klawiatura pełnej aplikacji Qt nie były sprawdzane.
