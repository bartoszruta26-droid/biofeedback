# Desktop: zamknięcie menu bez uruchamiania polecenia

Próba jest dla głównego okna Qt na pustym profilu testowym, bez
sprzętu, aktywnej sesji lub danych rzeczywistych. Zacznij w trybie
okna, na karcie **Diagnostyka**, bez otwartych dialogów. Nie naciskaj
Enter ani spacji na podświetlonych pozycjach.

| Menu | Podświetl strzałkami, bez aktywowania | Po naciśnięciu Esc |
| --- | --- | --- |
| **Aplikacja** | **Ustawienia programu…** | Menu się zamyka i nie otwiera okna ustawień. |
| **Widok** | **Pełny ekran** | Rozmiar okna się nie zmienia. Otwórz menu ponownie i sprawdź, czy znacznik pełnego ekranu nadal jest odznaczony. |
| **Pomoc** | **O aplikacji** | Menu się zamyka bez otwierania okna informacji. |

Po każdej próbie sprawdź, czy karta **Diagnostyka** pozostała aktywna,
gdzie jest fokus i czy można ponownie otworzyć menu klawiaturą.
Sam ruch zaznaczenia nie jest wykonaniem polecenia. Zapisz system
i wersję Qt; nie zakładaj tego samego sposobu wejścia na pasek menu
w każdym środowisku pulpitu.

W [kodzie okna](../../src/gui/MainWindow.cpp) potwierdzono nazwy akcji
i ich powiązania z wywołaniem lub przełączeniem stanu. Nie wykonano
próby klawiatury w działającym Qt.
