# Desktop: zmiana wyglądu bez utraty ustawień Diagnostyki

Użyj pustego profilu testowego Qt. Nie otwieraj kartoteki, pomiaru ani
rzeczywistych logów. Nie używaj polecenia czyszczenia.

1. W **Diagnostyka → Ustawienia widoku logów** wyłącz **Przewijaj
   automatycznie**, ustaw typ **ERROR** i wpisz w filtrze `proba-demo`.
   Zanotuj stan wszystkich trzech kontrolek.
2. Bez restartu otwórz **Aplikacja → Ustawienia programu**. W sekcji
   **Wygląd i nawigacja** wybierz drugi stały motyw i kliknij
   **Zastosuj**. Sprawdź zmianę wyglądu i powrót do Diagnostyki.
   Oczekuj, że przewijanie, typ i tekst filtra zachowają dotychczasowe
   wartości. Sprawdź same kontrolki, nie treść dziennika.
3. Uruchom program ponownie w tym samym profilu. Sprawdź zapis motywu
   i przewijania. Typ i tekst filtra są stanem widoku z poprzedniego
   uruchomienia, nie ustawieniami zapisywanymi razem z motywem.

[Okno programu](../../src/gui/MainWindow.cpp) stosuje arkusz stylów,
a [karta Diagnostyka](../../src/tab/DebugTab.cpp) zapisuje przewijanie
w osobnej grupie. Oczekiwania wynikają z kodu. Próby w Qt nie wykonano.
