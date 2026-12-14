# Diagnostyka Desktop: filtr treści a prefiks wiersza

Pole **Szukaj w treści logów** przeszukuje treść wiadomości. Godzina i etykieta typu dodane w nawiasach kwadratowych podczas wyświetlania nie są częścią tego wyszukiwania. Do typu służy osobny **Filtr wpisów**; jeżeli tekst wiadomości sam zawiera słowo użyte w etykiecie typu, pole tekstowe może je znaleźć.

## Próba na dwóch fikcyjnych wpisach

W izolowanej instancji bez sprzętu przygotuj pustą historię i dwa wpisy: typ `INFO` z treścią „uruchomiono symulację”, a typ `DEBUG` z treścią „odczyt INFO scenariusza”. Nie dodawaj prawdziwych logów.

1. Wybierz kategorię **Wszystkie** i wpisz w polu treści `INFO`. Powinna zostać tylko wiadomość `DEBUG`, ponieważ `INFO` jest w jej treści. Nie powinien zostać pierwszy wiersz tylko dlatego, że ma prefiks `[INFO]`.
2. Bez czyszczenia pola tekstowego wybierz kategorię `INFO` (według nazwy widocznej w danej wersji). Jeżeli dziennik zawiera tylko te dwa wpisy, oczekuj **Widoczne: 0 / 2** i „Żaden wpis nie pasuje do filtrów.” Usuń wyłącznie tekst filtra: powinien wrócić pierwszy wiersz, a licznik ma pokazać **1 / 2**.

[Kod filtracji i budowy wiersza](../../src/tab/DebugTab.cpp) rozdziela dopasowanie treści, kategorię i prefiks prezentacji. To scenariusz do wykonania, nie wynik próby w oknie Qt.
