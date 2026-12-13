# Desktop: próba polecenia „O aplikacji”

Użyj pustego profilu testowego i otwórz dowolną kartę, na przykład
**Diagnostyka**. Nie podłączaj urządzenia ani nie rozpoczynaj sesji.

1. Otwórz menu **Pomoc** i wybierz **O aplikacji** klawiaturą. Sprawdź,
   czy pojawia się jedno okno z tytułem **O aplikacji** i numerem wersji.
   Zamknij samo okno przyciskiem, który oferuje dany system. Sprawdź,
   czy nadal widać tę samą kartę.
2. Zapisz skrót pokazywany przy tej pozycji menu. Zamknij menu i, mając
   aktywne główne okno, użyj pokazanego skrótu. Porównaj tytuł, treść
   i numer wersji z pierwszą próbą. Jeśli przy pozycji nie ma skrótu,
   oznacz tę część jako „nie sprawdzono”; nie wpisuj wyniku dla F1 na
   podstawie samej nazwy standardowego skrótu.
3. Zapisz wersję programu i Qt, system oraz to, czy po zamknięciu okna
   można ponownie otworzyć **Pomoc** klawiaturą bez przełączania karty.

[Kod menu i okna](../../src/gui/MainWindow.cpp) przypisuje do tej pozycji
skrót Qt `HelpContents` i jedno wywołanie okna informacyjnego. To instrukcja
odbioru, nie potwierdzenie zachowania skrótu ani fokusu w uruchomionym Qt.
