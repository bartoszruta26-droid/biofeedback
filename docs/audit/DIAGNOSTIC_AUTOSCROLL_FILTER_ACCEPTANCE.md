# Diagnostyka: odbiór natychmiastowego przewinięcia widoku

Próba dotyczy wyłącznie ustawienia **Przewijaj automatycznie** na karcie
**Diagnostyka**. Nie sprawdza generowania logów, stanu urządzeń ani polityki
zapisu. Użyj lokalnej próby Qt z odizolowanym katalogiem ustawień.

1. Przygotuj w próbie dostatecznie dużo fikcyjnych wierszy przez
   `DebugTab::addDebugMessage`, tak aby przewijanie było możliwe. Ustaw filtr
   na **ERROR** i dodaj na końcu jeden fikcyjny wpis **INFO**. Zanotuj liczbę
   widocznych i zachowanych wpisów oraz tekst ostatniego widocznego wiersza.
2. Wyłącz automatyczne przewijanie i przesuń widok na początek. Ponownie
   włącz opcję, nie dodając kolejnego komunikatu. Pasek ma od razu trafić na
   koniec **widocznych** wpisów; końcowy INFO nie ma się pojawić przy filtrze
   ERROR.
3. Sprawdź, że samo przełączenie nie zmieniło tekstu filtra, liczników ani
   zestawu wpisów. Ponownie wyłącz opcję i wybierz **Wszystkie**: fikcyjny
   INFO powinien być dostępny, bo wcześniej był tylko odfiltrowany.

Jeżeli pasek nie ma zakresu przewijania, zwiększ liczbę fikcyjnych wpisów
przed oceną. Nie sprawdzaj tego na prawdziwych logach ani przez podłączanie
urządzeń. Następnie usuń wyłącznie tymczasowy profil próby.

Podstawa: [DebugTab.cpp](../../src/tab/DebugTab.cpp), metody
`onAutoScrollToggled` i `updateLogControls`; izolowane dane w
[istniejącym teście karty](../../tests/debug_tab_menu_regression.cpp).
Kod potwierdza wywołanie odświeżenia przy przełączeniu; próba w Qt nie została
uruchomiona.
