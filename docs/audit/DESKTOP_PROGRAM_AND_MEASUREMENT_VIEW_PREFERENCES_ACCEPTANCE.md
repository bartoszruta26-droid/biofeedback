# Desktop: ustawienia programu nie zastępują ustawień karty Pomiary

Użyj pustego profilu testowego bez kartoteki, pomiaru, czujnika i plików
rzeczywistych. Sprawdzaj widoczność panelu, nie zawartość trendów.

1. W **Pomiary → Ustawienia karty** włącz **Pokaż trendy**. Zanotuj stan
   pola wyboru i to, czy panel jest widoczny. Pusty panel w profilu
   testowym nie jest dowodem usterki.
2. Bez opuszczania karty otwórz **Aplikacja → Ustawienia programu**.
   Zmień stały motyw w sekcji **Wygląd i nawigacja** i wybierz **Zastosuj**.
   Po zamknięciu okna sprawdź osobno: motyw menu się zmienił, pole
   **Pokaż trendy** nadal jest zaznaczone, a panel nadal jest widoczny.
3. Wyłącz **Pokaż trendy** w karcie. Sprawdź, że panel się ukrył, lecz
   motyw menu się nie cofnął. Przywróć ustawienia początkowe.
   Ta próba dotyczy jednego uruchomienia, nie trwałości ustawienia po restarcie.

[Kod karty Pomiary](../../src/tab/MeasurementTab.cpp) steruje widocznością
panelu; [kod okna](../../src/gui/MainWindow.cpp) stosuje motyw nawigacji.
Sprawdzono instrukcję z kodem, ale nie wykonano próby w Qt.
