# Pomiary: zasięg skrótu zapisu statystyk CSV

Użyj pustego profilu Qt Desktop bez urządzenia, sesji i kartoteki.
Próba nie wymaga tworzenia żadnego pliku.

1. W karcie **Pomiary** otwórz **Zapisz…** i zanotuj skrót wyświetlony
   obok **Eksport statystyk do CSV…**. Jeśli go nie widać, nie zakładaj
   konkretnej kombinacji: oznacz próbę skrótu jako niewykonaną.
2. Zamknij menu bez wyboru, przenieś fokus Tabem na kontrolkę karty
   **Pomiary** i użyj odczytanego skrótu. Oczekuj jednego okna
   **Eksport statystyk pomiaru**, nie ostrzeżenia z zapisu JSON.
   Anuluj wybór pliku.
3. Przejdź do **Diagnostyki**, przenieś fokus na jedną z jej kontrolek i
   użyj tej samej kombinacji. Nie powinna otworzyć okna eksportu
   statystyk pomiaru. Jeśli system lub druga karta używa tej kombinacji
   do innej czynności, zanotuj ją oddzielnie. Nie zatwierdzaj zapisu.

[Kod karty](../../src/tab/MeasurementTab.cpp) przypisuje standardowy skrót
Qt do akcji CSV w obrębie karty i jej kontrolek; zapis JSON jest osobną
akcją. Instrukcję sprawdzono z kodem, ale próby w Qt nie wykonano.
