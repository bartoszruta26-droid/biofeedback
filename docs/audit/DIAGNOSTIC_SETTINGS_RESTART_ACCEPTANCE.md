# Diagnostyka: co zostaje po ponownym otwarciu

Dotyczy aplikacji Desktop, nie WebUI. Użyj pustego profilu testowego Qt,
bez czujnika, pomiarów ani rzeczywistych logów. Nie usuwaj logów.

1. Otwórz **Diagnostyka → Ustawienia widoku logów**. Wyłącz
   **Przewijaj automatycznie**, wybierz typ **ERROR** i wpisz
   fikcyjną frazę w filtrze tekstowym. Zapisz stan trzech kontrolek.
2. Przejdź na **Pulpit** i wróć do **Diagnostyki** bez zamykania programu.
   Zapisz, czy filtr, fraza i przewijanie pozostały takie same. To próba
   powrotu do tej samej karty, nie próba trwałego zapisu.
3. Zamknij i otwórz aplikację w tym samym profilu. Oczekiwany wynik:
   automatyczne przewijanie nadal jest wyłączone, typ wpisów wraca do
   **Wszystkie**, a pole tekstowe jest puste. Sprawdź każdą kontrolkę
   osobno. Na koniec przywróć pierwotną wartość przewijania w profilu próbnym.

[Kod karty](../../src/tab/DebugTab.cpp) zapisuje ustawienie przewijania,
a [test karty](../../tests/debug_tab_menu_regression.cpp) odtwarza
widok ze wspólnym katalogiem testowych ustawień. Ręcznego scenariusza
w działającym Qt nie wykonano. Nie wyciągaj z tej próby wniosków
o archiwizacji wpisów ani synchronizacji z WebUI.
