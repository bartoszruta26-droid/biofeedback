# Trening: odbiór dialogu wczytywania planu CSV

Scenariusz ręczny dla Qt Desktop. Użyj profilu testowego, bez sprzętu,
aktywnej sesji i danych rzeczywistych. Nie uruchamiaj treningu.

## Przygotowanie

W karcie **Trening** przygotuj krótki fikcyjny plan i zachowaj go lokalnie
przez **Plan… → Eksportuj plan CSV…**. Przygotuj osobny, poprawny plik z co
najmniej dwoma ćwiczeniami, których nazwy różnią się od bieżącego planu.
Zrób jego kopię
i w ostatnim niepustym wierszu zamień wartość w kolumnie `Serie` na
`nie-liczba`. Zostaw wcześniejszy wiersz poprawny, żeby próba wykryła
ewentualne częściowe wczytanie.

| Czynność w **Plan… → Wczytaj plan CSV…** | Oczekiwany wynik |
|---|---|
| Otwórz dialog i wybierz **Anuluj**. | Brak komunikatu o imporcie; lista ćwiczeń i ich kolejność bez zmian. |
| Wybierz plik z błędem w ostatnim wierszu. | Pojawia się komunikat **Nie udało się wczytać planu**. Bieżący plan pozostaje w całości; poprawny wcześniejszy wiersz z nowego pliku nie trafia na listę. |
| Po zamknięciu błędu wybierz poprawny plik. | Pojawia się **Wczytano plan treningowy**. Lista odpowiada nowemu plikowi i zastępuje poprzedni plan, zamiast dopisywać do niego ćwiczenia. |

Zapisz wersję Qt, system i wynik każdego kroku oddzielnie. Odczyt kodu nie
potwierdza zachowania natywnego dialogu. [Test regresji importu](../../tests/training_tab_process_restart_regression.cpp)
wywołuje import bezpośrednio, bez dialogu; [kod karty](../../src/tab/TrainingTab.cpp)
łączy wybór pliku z komunikatem. Zobacz też [opis eksportu](TRAINING_EXPORT_DIALOGS.md).
