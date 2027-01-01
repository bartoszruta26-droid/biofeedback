# Plan treningowy CSV: kropka dziesiętna a pełne sekundy

W pliku planu przecinek oddziela kolumny. Dla ułamkowej wartości siły użyj kropki, niezależnie od języka interfejsu. Samo objęcie liczby cudzysłowem nie zmienia formatu liczbowego. Odpoczynek musi być liczbą całych sekund, nawet jeśli ma w pliku poprawną kropkę dziesiętną.

W lokalnej instancji bez sprzętu przygotuj trzy odrębne pliki z nagłówkiem `name,series,reps,force,rest,game` i jednym z poniższych wierszy. Użyj fikcyjnego planu; nie uruchamiaj treningu.

| Wiersz danych | Oczekiwany wynik importu |
|---|---|
| `proba,2,3,12.5,15,none` | Wczytanie; odczyt siły 12,5 N i odpoczynku 15 s. |
| `proba,2,3,"12,5",15,none` | Odrzucenie: pole pozostaje jednym polem CSV, ale przecinek nie jest prawidłowy w tej konwersji liczbowej. |
| `proba,2,3,12.5,15.5,none` | Odrzucenie: odpoczynek ma część ułamkową. |

Najpierw wczytaj poprawny plik, a potem sprawdź, czy obie odrzucone próby pozostawiają poprzedni plan bez zmian. Nie dodawaj jednostek do pól liczbowych i sprawdź układ kolumn po edycji w arkuszu.

[Importer i walidacja](../../src/tab/TrainingTab.cpp), [konwersja liczb w Qt](https://doc.qt.io/archives/qt-5.15/qstring.html#toDouble). Oczekiwania wynikają z kodu; próby Qt nie uruchamiano.
