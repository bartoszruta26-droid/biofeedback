# TUI: poziome strzałki nie otwierają pozycji menu

Próba dla testowego terminala co najmniej 72 × 25, bez czujnika, treningu
i rzeczywistych kart. Nie używaj skrótów połączenia ani zapisu.

1. Naciśnij **Home**, a potem **Enter**, aby otworzyć **Pulpit**. Następnie
   naciśnij **End**, ale nie używaj Enter. Zaznaczenie ma wskazać
   **Ustawienia**, a otwarty panel ma pozostać na Pulpicie.
2. Naciśnij **←**, a potem **→**. Ani zaznaczenie, ani otwarty panel nie
   powinny się zmienić. Strzałki poziome nie służą do wybierania modułu.
3. Naciśnij **Enter** i sprawdź, czy otworzyły się **Ustawienia**. Użyj
   **↑** bez Enter, potem ponownie **←** i **→**. Zaznaczenie ma pozostać
   na **Diagnostyce**, a panel na **Ustawieniach**.

Poziome strzałki są obsługiwane wewnątrz otwartego modułu **Pacjenci**
lub **Urządzenia**, gdy dostępny jest odpowiedni wybór. Ten scenariusz
sprawdza wyłącznie ruch pomiędzy modułami, nie wybór kart ani portów.

Powiązania klawiszy potwierdzono w `src/tui/main.cpp`. Próby w działającym
terminalu nie wykonano.
