# Desktop: dostępność kart przy zmianie stanu sesji

Ten scenariusz dotyczy głównego paska zakładek, nie menu **Aplikacja**
ani przycisków rozpoczynania sesji. Użyj testowej instancji z atrapami
stanów i pustym profilem. Nie uruchamiaj prawdziwego pomiaru lub
treningu i nie otwieraj kartoteki.

| Stan podany przez atrapę | Pacjenci | Pomiary | Gry |
| --- | --- | --- | --- |
| Brak aktywnej lub wstrzymanej sesji | Dostępna | Dostępna | Dostępna |
| Aktywny pomiar | Niedostępna | Dostępna | Niedostępna |
| Aktywny trening, bez pomiaru | Niedostępna | Niedostępna | Dostępna |
| Trening w pauzie, bez pomiaru | Niedostępna | Niedostępna | Dostępna |
| Stan po zakończeniu sesji | Dostępna | Dostępna | Dostępna |

Porównaj stan zakładek i to, czy da się do nich wejść klawiaturą.
Zapisz osobno stan niedostępny i rzeczywiste pominięcie pozycji przez
strzałki. Sprawdź powrót dostępności po zmianie stanu na spoczynkowy.
Jeśli nie masz atrapy, nie wymuszaj tych stanów: odnotuj brak próby.

[Warunki w oknie głównym](../../src/gui/MainWindow.cpp) obejmują
również trening w pauzie. [Audyt menu](DESKTOP_MENU_MODERNIZATION.md)
wskazuje tę kontrolę jako otwarty etap. Tabelę sprawdzono źródłowo;
nie wykonano próby klawiatury w działającym Qt.
