# Desktop: klawiaturowy powrót z okna O aplikacji

Próba dotyczy otwartego okna **O aplikacji**, nie samego anulowania
polecenia na pasku menu. Użyj pustego profilu testowego: bez czujnika,
aktywnego treningu i rzeczywistych danych.

1. Na karcie **Diagnostyka** ustaw fokus w polu filtra. Zapisz nazwę
   kontrolki. Otwórz klawiaturą **Pomoc → O aplikacji**.
2. Sprawdź, czy dialog ma tytuł **O aplikacji** i pokazuje wersję.
   Klawisz Tab nie powinien przenosić fokusu do kontrolek głównego okna,
   gdy dialog jest otwarty. Zamknij dialog jego przyciskiem, używając
   klawiatury.
3. Potwierdź, że **Diagnostyka** jest nadal aktywna i że można wrócić
   do filtra bez myszy. Zapisz, gdzie fokus pojawił się po zamknięciu.
   Jeśli nie wrócił na filtr, zanotuj, czy pozostał na dostępnym
   elemencie, czy trzeba było odzyskać go ręcznie.
4. Powtórz próbę standardowym skrótem pomocy, jeśli Qt udostępnia
   go na tej platformie. Brak przypisania skrótu zapisz oddzielnie
   od problemu z fokusem po zamknięciu dialogu.

[Kod głównego okna](../../src/gui/MainWindow.cpp) potwierdza powiązanie
akcji z oknem informacji. Zachowanie klawiatury i fokusu wymaga próby
w uruchomionym Qt; ten dokument nie jest zapisem przeprowadzonego testu.
