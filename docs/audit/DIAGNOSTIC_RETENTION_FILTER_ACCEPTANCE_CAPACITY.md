# Diagnostyka: odróżnij wpis ukryty od wpisu wypartego z bufora

Licznik **Widoczne: X / Y** pokazuje bieżący widok i bieżący bufor,
a nie liczbę wszystkich komunikatów od uruchomienia. Zmiana filtra może
odsłonić tylko wpisy nadal przechowywane. Przy pełnym buforze nowa
wiadomość wypiera najstarszą, nawet gdy żadna z nich nie pasuje do filtra.

Próba tylko na fikcyjnych komunikatach w odizolowanym teście karty,
bez czujnika i bez rzeczywistych logów. Po wyczyszczeniu próbnej historii
ustaw pojemność na 3 przez `DebugTab::setMaxLines(3)` i filtr **ERROR**.
Nie wpisuj frazy w pole wyszukiwania.

| Krok | Widok ERROR | Zachowane wpisy, od najstarszego |
| --- | --- | --- |
| Dodaj kolejno INFO-A, ERROR-B i INFO-C. | B; 1 / 3 | A, B, C |
| Dodaj INFO-D. Ukryty A wypada z bufora. | B; 1 / 3 | B, C, D |
| Dodaj INFO-E. Widoczny B wypada z bufora. | Brak dopasowań; 0 / 3 | C, D, E |
| Przełącz filtr na **Wszystkie** bez dodawania wpisu. | C, D, E; 3 / 3 | C, D, E |

Po ostatnim kroku nie powinny wrócić ani A, ani B. W stanie **0 / 3**
sprawdź też, że eksport widoku jest nieaktywny, a przycisk czyszczenia
jest nadal dostępny; nie naciskaj go w tej próbie.

Podstawa: [kod karty](../../src/tab/DebugTab.cpp) oraz przypadki
w [regresji bufora i filtrów](../../tests/debug_tab_menu_regression.cpp).
Tych oczekiwań nie należy traktować jako wyniku próby Qt.
