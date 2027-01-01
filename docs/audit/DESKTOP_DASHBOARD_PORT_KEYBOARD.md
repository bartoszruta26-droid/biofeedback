# Pulpit Desktop: klawiaturowy wybór pola portu

Próba odbioru w lokalnym profilu testowym. Nie podłączaj czujnika i nie wybieraj **Połącz**. Jeśli potrzebujesz aktywnej listy do porównania, użyj wyłącznie syntetycznej listy portów podanej przez test; brak rzeczywistych portów nie oznacza awarii skrótu.

1. Na **Pulpicie**, gdy lista portów jest dostępna, odszukaj klawisz dostępu przypisany do etykiety **Połączenie z urządzeniem** w używanym języku. W polskim źródle oznaczono literę **D**; zapisz, czy system lub styl Qt faktycznie ją wyświetla. Nie wpisuj wyniku skrótu, którego nie da się odczytać.
2. Użyj klawisza dostępu z aktywnym głównym oknem. Fokus powinien znaleźć się na liście **portów**, nie na **Odśwież porty** ani **Połącz**. Samo przejście fokusu nie powinno zmienić wyboru portu. Osobno sprawdź dotarcie do tego pola Tabem i odnotuj, co ogłasza czytnik, jeśli jest dostępny.
3. Zapisz wersję Qt, system i stan listy (dostępna lub niedostępna). Jeśli lista jest nieaktywna, zapisz wynik jako „nie sprawdzono na aktywnej liście”, a nie „skrót nie działa”.

[Implementacja Pulpitu](../../src/gui/MainWindow.cpp) przypisuje etykietę do pola `devicePort`, a polecenie połączenia do osobnego przycisku. Odczyt źródła nie potwierdza zachowania klawiatury ani czytnika w uruchomionym Qt.
