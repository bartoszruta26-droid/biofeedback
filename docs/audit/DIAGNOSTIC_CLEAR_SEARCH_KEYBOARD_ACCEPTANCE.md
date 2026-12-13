# Diagnostyka: wyczyść wyszukiwanie bez usuwania logów

Użyj pustego profilu testowego z trzema fikcyjnymi komunikatami: INFO
„próba alfa”, INFO „próba beta” i ERROR „próba alfa”. Nie podłączaj urządzeń.

1. Ustaw kategorię **INFO**. Przejdź klawiszem **Tab** do pola
   **Szukaj w treści logów**. Wpisz „alfa”. Oczekiwany licznik: **1 / 3**.
2. Gdy fokus jest w polu, zaznacz całą jego zawartość i użyj **Backspace**.
   Powinny pojawić się oba wpisy INFO (**2 / 3**), bez zmiany kategorii.
   Jeżeli styl Qt pokazuje ikonkę czyszczenia w polu, w oddzielnej próbie
   użyj jej po ponownym wpisaniu frazy i porównaj wynik.
3. Pozostaw kategorię **INFO**. Wpisz `ALFA` i dodaj po dwie spacje
   z obu stron: nadal ma zostać tylko wpis INFO „próba alfa” (**1 / 3**).
   Zastąp cały tekst samymi spacjami. Pole nie jest puste,
   ale wyszukiwanie ma traktować je jak pustą frazę: znów **2 / 3**.
   Zanotuj licznik w obu przypadkach, nie tylko to, czy zmienił się widok.
4. Wybierz **Wszystkie**. Powinny wrócić trzy wpisy (**3 / 3**).
   **Nie naciskaj Wyczyść logi**: to osobna akcja usuwająca historię, a nie
   alternatywa dla wyczyszczenia pola.

[Kod karty](../../src/tab/DebugTab.cpp) aktualizuje filtr po zmianie tekstu
i wiąże kasowanie logów z osobnym przyciskiem. Zapisz wynik licznika i dostęp
do pola oddzielnie. Scenariusza nie wykonano w działającym Qt.
