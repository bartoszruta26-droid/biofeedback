# TUI: te same klawisze menu na różnych profilach terminala

Próba odbiorowa na syntetycznej nawigacji, bez urządzeń, sesji ani danych
pacjentów. Sprawdza osobno odczyt klawiszy przez ncurses oraz reakcję
aktualnego kodu menu. Nie zastępuje testu na fizycznej konsoli Linux
ani w uruchomionym multiplekserze.

| Profil terminfo | Góra/dół | Home/End |
| --- | --- | --- |
| `xterm-256color` | `ESC O A` / `ESC O B` | `ESC O H` / `ESC O F` |
| `linux` | `ESC [ A` / `ESC [ B` | `ESC [ 1 ~` / `ESC [ 4 ~` |
| `screen` | `ESC O A` / `ESC O B` | `ESC [ 1 ~` / `ESC [ 4 ~` |

W tabeli spacje rozdzielają znaki sekwencji; nie są jej częścią. Zaczynając
od Pulpitu, podaj kolejno `End`, strzałkę w górę, Enter, `Home`, strzałkę
w dół, Enter. Zaznaczenie przechodzi przez Ustawienia, Diagnostykę, Pulpit
i Pomiary. Otwarty widok zmienia się tylko po Enterze: z Pulpitu na
Diagnostykę, a potem na Pomiary.

W prywatnym pseudoterminalu trzy konfiguracje ncurses poprawnie odczytały
wszystkie 18 zdarzeń. Te same kody sprawdzono na wyodrębnionej obsłudze
menu C++ i oryginalnym `TuiModel`. Kontrpróba: celowa aktywacja modułu po
`End` została wykryta. Nie uruchamiano pełnego TUI ani sprzętu.
