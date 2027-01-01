# Desktop: standardowy skrót ustawień i jedno okno dialogowe

To próba skrótu przy zamkniętym menu, nie litery używanej w rozwiniętym menu **Aplikacja**. Użyj lokalnej aplikacji z pustym profilem testowym, bez czujnika i bez aktywnej sesji.

1. W menu **Aplikacja → Ustawienia programu…** sprawdź, czy obok nazwy widnieje skrót. Zapisz dokładną kombinację lub „brak widocznego skrótu”. Aplikacja używa standardowej akcji Qt `Preferences`, a nie wpisanej na stałe kombinacji.
2. Jeśli menu pokazuje kombinację, zamknij je bez wyboru, ustaw fokus w głównym oknie i użyj skrótu. Powinno pojawić się jedno okno **Ustawienia programu**. Jeśli kombinacji nie ma, oznacz próbę globalnego skrótu jako niewykonaną i otwórz ustawienia z menu.
3. Nie zamykając ustawień, przełącz fokus z powrotem do głównego okna i jeszcze raz wybierz tę samą akcję. Oczekuj powrotu do istniejącego okna, nie drugiej kopii. Wybierz **Anuluj** i sprawdź, że żadne drugie okno ustawień nie zostało otwarte i że z menu można ponownie otworzyć ustawienia.

Zapisz system, wersję Qt, metodę otwarcia i wynik ponownego wywołania. Jeśli działa tylko wybór z menu, zapisz to osobno od błędu otwierania dialogu. [Kod menu i dialogu](../../src/gui/MainWindow.cpp) potwierdza powiązanie akcji i ponowne użycie okna; nie potwierdza kombinacji klawiszy ani fokusu na danej platformie.
