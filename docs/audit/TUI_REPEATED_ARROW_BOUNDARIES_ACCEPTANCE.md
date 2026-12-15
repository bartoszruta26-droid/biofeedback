# TUI: powtarzane strzałki na końcach menu

Przytrzymanie strzałki na pierwszej lub ostatniej pozycji nie przewija
menu w kółko. Zaznaczenie i otwarty moduł są niezależne. Dopiero Enter
otwiera zaznaczony moduł.

## Izolowana próba ncurses

Początkowo zaznaczona i otwarta była pierwsza pozycja. W prywatnym
pseudoterminalu xterm odczytano kody ncurses. Następnie przekazano je
izolowanemu fragmentowi obsługi menu skompilowanemu z modelem C++:

1. `End` i trzy razy strzałka w dół: zaznaczenie zatrzymuje się na
   ostatniej pozycji, a pierwsza pozostaje otwarta.
2. Enter otwiera ostatnią pozycję. `Home` i trzy razy strzałka w górę:
   zaznaczenie zatrzymuje się na pierwszej, a ostatnia pozostaje otwarta.
3. Enter otwiera pierwszą pozycję.

Sprawdzono dziesięć kolejnych zdarzeń. Kontrpróba z celowym zawijaniem
zaznaczenia wykryła rozbieżność. Test nie uruchamiał całego interfejsu
ani sprzętu; fizyczne przytrzymanie klawisza zastąpiono serią kodów.
