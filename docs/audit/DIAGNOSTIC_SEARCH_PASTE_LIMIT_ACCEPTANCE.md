# Diagnostyka: granica długości wklejanego filtra treści

Próba odbiorowa dla izolowanej karty Desktop. Użyj tylko fikcyjnych danych, bez czujnika i bez prawdziwego dziennika.

1. Przygotuj wyłącznie na potrzeby próby trzy ciągi zaczynające się od `ŻÓŁĆ-`: odpowiednio o długości 255, 256 i 257 znaków. Dopełnij je zwykłymi literami, bez znaków spoza podstawowej płaszczyzny Unicode. Ostatni znak ciągu 257-znakowego niech będzie inny niż wypełnienie.
2. Wklej po kolei każdy ciąg do pustego pola „Szukaj w treści logów”. Oczekuj odpowiednio 255, 256 i 256 znaków w polu. Trzecie wklejenie ma zachować dokładnie pierwszych 256 znaków, bez zmiany polskich liter.
3. Rozpocznij z 255 znakami w polu i ustaw kursor na końcu. Wklejenie dwóch liter powinno dodać tylko pierwszą. Wyczyszczenie pola powinno przywrócić możliwość wklejenia od początku. Nie czyści historii ani nie zmienia osobnego filtra typu.

Cztery przypadki i wyczyszczenie pola sprawdzono bez okna w izolowanym widżecie Qt, korzystając z lokalnej próby wklejenia. Limit 256 wynika z ustawienia `diagnosticTextFilter` w `DebugTab::setupUI`. Nie uruchamiano pełnej karty ani aplikacji.

## Znaki spoza BMP: osobna próba odbiorowa

Limit dotyczy jednostek UTF‑16, nie liczby znaków widocznych na ekranie. Do próby użyj syntetycznego znaku `🌱`, który zajmuje dwie jednostki. Przygotuj prefiksy z kroku 1 o długości 254, 255 i 256 jednostek.

| Próba | Kryterium odbioru po poprawce | Obserwacja w izolowanym QLineEdit Qt 5.15.15 |
|---|---|---|
| Wklejenie całego prefiksu i `🌱` do pustego pola albo dopisanie `🌱` na końcu prefiksu 254 | Pole zawiera pełny znak i 256 jednostek | Pełny znak |
| To samo dla prefiksu 255 | Pole nie zawiera osamotnionej części pary UTF‑16; prefiks pozostaje bez zmian | Pole zostawia pierwszą część pary zamiast pełnego znaku |
| To samo dla prefiksu 256 | Prefiks bez zmian, znak nie mieści się | Prefiks bez zmian |
| Zastąpienie jednej lub dwóch końcowych liter znakiem `🌱` w polu o długości 256 | Jedna wolna jednostka nie może zostawić niepełnego znaku; dwie pozwalają wkleić go w całości | Jedna pozostawia pierwszą część pary, dwie mieszczą cały znak |

Naruszenie rozpoznaj po osamotnionej jednostce z zakresu `D800–DBFF` na końcu, nie po samym wyglądzie glifu lub liczbie jednostek. Odtworzono osiem operacji na samym polu tekstowym, bez pełnej karty, rzeczywistych logów i sprzętu. To zapis ograniczenia i kryterium przyszłej poprawki, nie potwierdzenie jej wdrożenia.
