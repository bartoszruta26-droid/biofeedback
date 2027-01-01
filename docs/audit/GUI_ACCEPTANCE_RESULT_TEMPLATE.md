# Karta wyniku odbioru interfejsu

Wypełnij jeden rekord dla jednej próby i jednej sprawdzanej wersji.
Jeśli ten sam scenariusz sprawdzasz na dwóch platformach, wypełnij dwa rekordy.
Zapisuj tu wyniki; instrukcję i kryteria zachowaj w pliku scenariusza.

| Pole | Co wpisać |
| --- | --- |
| Scenariusz | Link lub ścieżka i sprawdzony krok; podaj oczekiwany wynik. |
| Badana wersja | Pełny SHA albo wersja gotowej kompilacji z przypisanym SHA. Nie podstawiaj aktualnego `main` za wcześniej badaną wersję. |
| Środowisko | System i klient. Dla Desktop podaj wersję Qt; dla WebUI przeglądarkę i rozmiar obszaru strony; dla TUI terminal i rozmiar w kolumnach × wierszach. Podaj czytnik tylko wtedy, gdy był używany. |
| Rodzaj kontroli | Źródło / automatyczna symulacja / ręczna w działającym kliencie. Gdy było ich kilka, użyj osobnych rekordów. |
| Wynik | Zaliczone / niezaliczone / niewykonane. Wpisz, co faktycznie zaobserwowano, lub powód niewykonania. |
| Dowód | Nazwa i polecenie testu, link do przebiegu CI albo krótki zapis czynności i obserwacji, zależnie od rodzaju kontroli. |
| Pozostałe próby | Wskaż, których warunków dowód nie obejmuje, np. prawdziwego kursora fokusu lub ogłoszenia czytnika. |

Jeżeli w trakcie próby narzędzie odebrało fokus stronie lub nie udało się
osiągnąć badanego widoku, oznacz dany krok jako **niewykonany** i podaj
przyczynę. Jeśli widok był osiągalny, lecz obserwacja różni się od oczekiwanej,
zapisz **niezaliczone** wraz z różnicą. Nie używaj „zaliczone”, gdy jedynym
dowodem jest sam opis scenariusza. Używaj pustych profili lub fikcyjnych
danych; nie dołączaj prawdziwych kartotek, danych logowania ani pełnych logów.

Zobacz [strategię i zakres szybkich kontroli](GUI_TEST_STRATEGY.md) oraz
[standard dokumentacji](../STANDARD_DOKUMENTACJI.md).
