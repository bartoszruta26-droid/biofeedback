# TUI: Home i End bez modyfikatora

Użyj izolowanego terminala `xterm-256color` bez czujnika, pomiaru i prawdziwych danych. Zacznij od zaznaczenia w środku menu i osobno zapisz nazwę otwartego modułu.

1. Naciśnij **Shift+Home**, a potem **Shift+End**. Gdy terminal wysyła osobne kody tych kombinacji, zaznaczenie i otwarty moduł pozostają takie same. Jeśli emulator używa tych kombinacji do własnego przewijania, nie przypisuj jego reakcji aplikacji.
2. Naciśnij zwykły **Home**, a potem **End**. Zaznaczenie powinno przejść na pierwszą, a następnie ostatnią pozycję. Moduł pozostaje otwarty, dopóki nie zatwierdzisz wyboru przez Enter.

W prywatnym pseudoterminalu zweryfikowano cztery osobne kody ncurses z włączoną obsługą klawiszy. Przełącznik głównej pętli rozpoznaje zwykłe kody Home i End, bez osobnych gałęzi dla wariantów z Shift. Nie uruchomiono pełnego TUI.
