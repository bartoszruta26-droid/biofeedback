# WebUI: wyjście Tabem z menu mobilnego bez utraty fokusu

Użyj lokalnej instancji WebUI z pustą bazą i kontem testowym. Nie używaj
produkcji, danych ani sprzętu. Po zwykłym logowaniu otwórz **Pulpit**;
ustaw szerokość obszaru strony na 600 pikseli CSS i zapisz adres.

1. Klawiszem Tab przejdź do **Menu nawigacji** i otwórz je Enterem.
   Fokus powinien trafić na jedną z pozycji menu. Bez wybierania modułu
   używaj klawisza Tab aż fokus wyjdzie z panelu. Nie naciskaj Esc.
2. Gdy fokus dotrze do innej kontrolki poza panelem i poza przełącznikiem
   menu, panel ma się zamknąć, a przycisk ma otrzymać
   `aria-expanded="false"`. Fokus powinien pozostać na nowej widocznej
   kontrolce, bez powrotu na przycisk. Adres i aktywny moduł nie zmieniają się.
3. Powtórz próbę w kierunku **Shift+Tab**. Jeżeli fokus trafi bezpośrednio
   na przycisk **Menu nawigacji**, to nie jest jeszcze wyjście z całego
   obszaru menu: przycisk ma zachować stan rozwinięty. Kontynuuj do innej
   kontrolki strony. Jeżeli fokus zamiast tego trafi do interfejsu
   przeglądarki, zanotuj to oddzielnie; nie licz jako przejścia do kontrolki strony.

Zapisz przeglądarkę, kierunek, pierwszą kontrolkę poza panelem i to,
czy stała się widoczna i nadal miała fokus po zamknięciu. Nie zakładaj
tej samej kolejności kontrolek na wszystkich platformach.

[Obsługa fokusu](../../platforms/webui/app.js) i [regresja zdarzeń
fokusu](../../platforms/webui/app-navigation.test.js) potwierdzają
zamknięcie bez przekierowania fokusu. Nie potwierdzają rzeczywistej
kolejności Tab w przeglądarce; sprawdź ją oddzielnie.
