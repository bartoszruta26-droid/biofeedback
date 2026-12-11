# Desktop: próba klawiaturowa głównego paska zakładek

To scenariusz odbioru głównej nawigacji Qt, a nie dwóch wewnętrznych
pasków karty Konspekty. Użyj profilu testowego bez otwartej kartoteki,
danych pomiarowych i podłączonych urządzeń. Nie uruchamiaj pomiaru ani gry.

1. W stanie spoczynku otwórz **Pulpit**. Przejdź klawiszem **Tab** lub
   **Shift+Tab** do paska zakładek. Z czytnikiem sprawdź, czy pasek można
   rozpoznać jako **Główna nawigacja**, a wybrana zakładka ma własną nazwę
   i odróżnialny stan zaznaczenia. Zapisz rzeczywiście ogłoszony tekst.
2. Gdy fokus jest na pasku, użyj strzałek. W aplikacji bez aktywnej sesji
   porządek etykiet w kodzie to **Pulpit → Pacjenci → Pomiary → Konspekty →
   Gry → Diagnostyka**. Wejście na kartę nie oznacza naciśnięcia jej przycisku
   Start. Nie otwieraj rekordów. Zapisz, które pozycje w tej konfiguracji
   zostały faktycznie pominięte lub nie były dostępne.
3. Na karcie **Konspekty** przejdź z głównego paska do wewnętrznego paska
   ustawień. Strzałki na wewnętrznym pasku nie powinny przenosić na inną
   główną kartę. Wróć **Shift+Tab**, aż fokus znów trafi na główny pasek,
   i sprawdź, czy strzałka przełącza teraz główną kartę.
4. Zanotuj system, wersję Qt i ewentualny czytnik. Oddziel brak widocznego
   fokusu, brak ogłoszenia nazwy i błędne przełączenie karty: to trzy różne
   wyniki, nawet gdy pojawiają się po tym samym klawiszu.

Odniesienia: [budowa głównego paska](../../src/gui/MainWindow.cpp) i
[nazwane wewnętrzne paski](../../src/tab/OutlineTab.cpp). Sprawdzono nazwy
i kolejność w kodzie; aplikacji ani czytnika ekranu nie uruchomiono.
