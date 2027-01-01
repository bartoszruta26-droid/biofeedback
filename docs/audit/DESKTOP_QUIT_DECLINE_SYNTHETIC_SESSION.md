# Desktop: odmowa zamknięcia przy syntetycznej wstrzymanej sesji

Ta próba sprawdza **niezamknięcie** programu po wybraniu **Nie**. Użyj przygotowanego stanu wstrzymanej sesji z fikcyjnego punktu kontrolnego. Nie używaj czujnika, rzeczywistej kartoteki ani sesji z niezapisanymi danymi. Gdy nie masz takiej instancji, zapisz „nie wykonano próby z sesją”; zwykłe zamknięcie pustego programu jej nie zastępuje.

1. Przy otwartym głównym oknie i wstrzymanym treningu wybierz **Aplikacja → Zakończ**. Sprawdź, czy dialog **Potwierdzenie** ostrzega o trwającej sesji i wskazuje **Nie** jako domyślną odpowiedź. Wybierz **Nie**; okno ma pozostać otwarte, a testowy trening nadal wstrzymany.
2. Bez zmiany testowego stanu spróbuj zamknąć okno przyciskiem jego ramki (jeśli system go udostępnia). Sprawdź to samo ostrzeżenie i odmów. Zapisz wyniki osobno dla menu i ramki. W tej próbie nie wybieraj **Tak**.
3. Porównaj z osobną instancją bez sesji: polecenie **Zakończ** nie powinno pytać o przerwanie sesji. To próba kontrolna, nie potwierdzenie działania odmowy.

[MainWindow](../../src/gui/MainWindow.cpp) podłącza obie drogi do obsługi zamykania, uwzględnia pauzę i przerywa zamknięcie przed zapisem ustawień przy odmowie. [Test statyczny](../../tests/desktop_presentation_regression.py) sprawdza tę ścieżkę w kodzie; nie potwierdza dialogu, fokusu ani zachowania Qt na pulpicie.
