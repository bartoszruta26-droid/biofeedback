# Pomiary: klawiaturowa próba potwierdzenia resetu

Użyj testowego Qt Desktop, bez czujnika i bez danych rzeczywistych.
Przygotuj widok z fikcyjnymi wynikami w zakończonej sesji oraz jej
wcześniej zapisany plik testowy. W pustej sesji dialog potwierdzenia
może się nie pojawić, więc nie zastępuj nią tej próby.

1. Przejdź klawiszem **Tab** do **RESET SESJI** i naciśnij spację.
   Sprawdź, czy w dialogu **Reset sesji** domyślnie wybrane jest **Nie**.
   Zostaw ten wybór i naciśnij **Enter**. Wyniki w widoku powinny pozostać.
2. Ponownie otwórz dialog i naciśnij **Esc**. Sprawdź jeszcze raz, że
   nic nie zniknęło, a przycisk resetu jest nadal osiągalny klawiaturą.
3. Otwórz dialog trzeci raz, wybierz jawnie **Tak** i zatwierdź. Widok
   bieżącej sesji powinien się wyczyścić. Porównaj zapisany wcześniej
   plik testowy z jego kopią kontrolną: ich zawartość powinna być taka sama.

Zapisz system, wersję Qt i osobne wyniki trzech prób. [Kod karty](../../src/tab/MeasurementTab.cpp)
blokuje reset podczas aktywnego pomiaru i ponownie sprawdza sesję po dialogu.
[Wspólny dialog](../../include/gui/ConfirmationDialog.hpp) akceptuje tylko
jawne **Tak**, a **Nie** jest domyślne i przypisane do **Esc**.
Odczyt kodu nie potwierdza faktycznego fokusu w oknie Qt.
