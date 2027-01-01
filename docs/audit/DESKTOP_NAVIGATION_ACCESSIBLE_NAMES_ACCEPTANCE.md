# Desktop: nazwy dostępności menu i paska kart

**Scenariusz odbioru z czytnikiem ekranu. Nie wykonano go w działającym Qt.** Użyj polskiego interfejsu i pustego profilu testowego, bez czujnika, aktywnej sesji ani kartoteki. Nie sprawdzaj wyłącznie widocznych napisów.

| Miejsce | Czego szukać w drzewie dostępności | Co sprawdzić klawiaturą i czytnikiem |
| --- | --- | --- |
| Pasek menu | Nazwa dostępna „Menu programu Biofeedback” | Czy można ustalić, że fokus znajduje się w menu, i rozpoznać wskazaną pozycję bez patrzenia na ekran? |
| Pasek głównych kart | Nazwa dostępna „Główna nawigacja” | Czy można odróżnić pasek kart od menu i rozpoznać faktycznie wybraną kartę? |

1. Sprawdź najpierw obie nazwy programowo w drzewie dostępności na tej samej kompilacji. Jeśli system przenosi menu poza okno, zapisz, gdzie pojawia się jego reprezentacja; nie podstawiaj innego elementu.
2. Przejdź do menu, wróć bez wybierania polecenia, a potem przejdź do paska kart. Zapisz osobno informację o nazwie elementu, fokusie i wybranej karcie. Fokus i wybór nie są tym samym.
3. Jeżeli nazwy są w drzewie, ale czytnik ich nie wypowiada, zapisz konfigurację, komunikat i sposób dotarcia do elementu. Nie zaliczaj próby odsłuchu na podstawie samego drzewa. Dopuszczalna jest inna kolejność wypowiedzi czytnika; istotne jest rozróżnienie obu miejsc.

Zapisz SHA kompilacji, system, wersję Qt i czytnika. Daj osobne wyniki dla drzewa, poruszania się i komunikatów czytnika. [Kod MainWindow](../../src/gui/MainWindow.cpp) potwierdza ustawienie obu nazw; [próba klawiatury głównych kart](DESKTOP_MAIN_TAB_KEYBOARD_ACCEPTANCE.md) pozostaje osobna.
