# Desktop: Esc na liście motywów i w oknie ustawień

Próba klawiatury w pustym profilu testowym, bez urządzenia, pomiaru
lub danych rzeczywistych. Zacznij od zapisanego motywu **Jasny**.
Nie naciskaj **Zastosuj** podczas właściwej próby.

1. Otwórz **Aplikacja → Ustawienia programu** i przenieś fokus klawiszem
   Tab do listy motywu. Rozwiń listę z klawiatury. Zapisz użyty klawisz,
   bo sposób rozwijania zależy od konfiguracji pulpitu.
2. Kiedy lista jest rozwinięta, naciśnij **Esc**. Sprawdź, czy zamknęła
   się sama lista, czy także całe okno. Oczekiwany wynik pierwszego
   naciśnięcia to zamknięta lista i nadal otwarte ustawienia.
3. Przy zamkniętej liście wybierz **Ciemny** z klawiatury, bez zatwierdzania
   całego okna. Upewnij się, że lista nie jest już rozwinięta. Naciśnij
   **Esc**. Oczekiwany wynik: okno ustawień się zamyka, a motyw aplikacji
   pozostaje jasny.
4. Otwórz ustawienia ponownie. Oczekiwany wybór nadal to **Jasny**.
   Jeśli próba nie wyjdzie, zapisz po którym Esc, gdzie był fokus i czy
   okno albo lista nadal były widoczne. Nie zaliczaj jej na podstawie
   samego działania przycisku **Anuluj**.

### Osobna próba: zamknięcie tylko okna ustawień

Powtórz z zapisanym motywem **Jasny** i wybraną kartą **Diagnostyka**.
W ustawieniach wybierz **Ciemny**, zamknij listę i nie naciskaj **Zastosuj**.
Użyj przycisku zamknięcia w nagłówku **okna ustawień**, nie głównego okna
aplikacji. Jeśli pulpit nie pokazuje tego przycisku, oznacz próbę jako
niewykonaną zamiast zastępować ją przez **Esc**.

Sprawdź oddzielnie: główne okno nadal pokazuje **Diagnostykę**, wygląd
menu pozostaje jasny, a po ponownym otwarciu lista pokazuje **Jasny**.
Jeśli którykolwiek wynik się różni, zanotuj wersję Qt i środowisko pulpitu.
To próba odrzucenia szkicu przez systemowy przycisk okna dialogowego.
Nie obejmuje zamknięcia całej aplikacji ani użycia klawisza Esc.

[Kod okna](../../src/gui/MainWindow.cpp) potwierdza osobne użycie listy
motywu, zatwierdzanie zapisu i odrzucanie przez Anuluj. Kolejność obsługi
Esc to próba w konkretnym środowisku Qt, jeszcze niewykonana.
