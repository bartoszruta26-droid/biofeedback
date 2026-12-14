# Trening: zamknij menu Plan bez wyboru pliku

W pustym profilu testowym wejdź do **Trening → Konfiguracja ćwiczenia**. Nie uruchamiaj treningu, nie podłączaj czujnika i nie używaj prawdziwej kartoteki.

1. Przejdź klawiszem Tab do **Plan…** i otwórz menu klawiaturą. Zanotuj użyty klawisz. W menu są **Wczytaj plan CSV…** i **Eksportuj plan CSV…**. Jeśli używasz czytnika, sprawdź nazwę menu **Pliki planu treningowego**.
2. Przenieś zaznaczenie strzałką bez potwierdzania polecenia. Naciśnij **Esc**. Oczekuj zamknięcia menu, bez okna pliku, komunikatu o zapisie ani zmiany planu. Zanotuj faktyczne miejsce fokusu.
3. Wróć klawiaturą do **Plan…** i otwórz je ponownie. Obie akcje powinny pozostać dostępne tak samo jak przed anulowaniem. Polecenie zapisu wyników treningu jest poza tym menu; nie używaj go w tej próbie.

[Kod karty](../../src/tab/TrainingTab.cpp) potwierdza nazwę menu, akcje i ich powiązania. Zachowania klawiatury ani fokusu nie sprawdzano w uruchomionym Qt.
