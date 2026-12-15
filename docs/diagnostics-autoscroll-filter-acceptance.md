# Diagnostyka Desktop: autoprzewijanie a bieżący filtr dziennika

Celem jest odróżnienie przesunięcia widoku od zmiany zawartości. Użyj tylko syntetycznych komunikatów w izolowanym profilu testowym, bez czujnika i bez prawdziwych logów.

1. Podaj fikcyjne wpisy o co najmniej dwóch typach. Wybierz jeden typ i wpisz frazę, którą zawiera wystarczająco wiele wpisów, by widok miał pionowy pasek przewijania. Zanotuj licznik **Widoczne**.
2. Wyłącz autoprzewijanie i przesuń widok trochę powyżej końca. Dodaj jeden pasujący wpis; nie wywołuj przy tym usuwania najstarszych wpisów z bufora. Widok nie powinien zostać automatycznie przeciągnięty na koniec. Wpis nadal należy do przefiltrowanego wyniku.
3. Włącz autoprzewijanie. Widok powinien od razu przejść na koniec przefiltrowanej listy, bez zmiany typu, frazy ani licznika względem poprzedniego kroku. Podaj jeszcze jeden **niepasujący** wpis: liczba widocznych pozostaje taka sama, choć liczba zachowanych może wzrosnąć.
4. Po wyczyszczeniu samej frazy filtr typu nadal obowiązuje. Nie traktuj zmiany widocznego fragmentu ani przejścia na koniec jako usunięcia lub ponownego zapisania wpisów.

Próba z pionowym paskiem Qt w odizolowanym widżecie potwierdza tylko mechanizm przewijania. Odbiór aplikacji wymaga wykonania powyższych kroków w Biofeedbacku Desktop.
