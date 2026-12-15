# Diagnostyka: granica długości wklejanego filtra treści

Próba odbiorowa dla izolowanej karty Desktop. Użyj tylko fikcyjnych danych, bez czujnika i bez prawdziwego dziennika.

1. Przygotuj wyłącznie na potrzeby próby trzy ciągi zaczynające się od `ŻÓŁĆ-`: odpowiednio o długości 255, 256 i 257 znaków. Dopełnij je zwykłymi literami, bez znaków spoza podstawowej płaszczyzny Unicode. Ostatni znak ciągu 257-znakowego niech będzie inny niż wypełnienie.
2. Wklej po kolei każdy ciąg do pustego pola „Szukaj w treści logów”. Oczekuj odpowiednio 255, 256 i 256 znaków w polu. Trzecie wklejenie ma zachować dokładnie pierwszych 256 znaków, bez zmiany polskich liter.
3. Rozpocznij z 255 znakami w polu i ustaw kursor na końcu. Wklejenie dwóch liter powinno dodać tylko pierwszą. Wyczyszczenie pola powinno przywrócić możliwość wklejenia od początku. Nie czyści historii ani nie zmienia osobnego filtra typu.

Cztery przypadki i wyczyszczenie pola sprawdzono bez okna w izolowanym widżecie Qt, korzystając z lokalnej próby wklejenia. Limit 256 wynika z ustawienia `diagnosticTextFilter` w `DebugTab::setupUI`. Nie uruchamiano pełnej karty ani aplikacji.
