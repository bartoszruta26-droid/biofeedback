# Odbiór diagnostyki: plik docelowy niedostępny podczas eksportu

Zakres: komunikat aplikacji Desktop, gdy zapis nie może się rozpocząć. To inny przypadek niż brak widocznych wpisów przed eksportem lub wyzerowanie listy po otwarciu okna wyboru pliku.

1. Użyj tymczasowego katalogu i wersji testowej z przynajmniej jednym widocznym wpisem syntetycznym. Nie otwieraj rzeczywistego dziennika i nie podłączaj urządzenia.
2. Najpierw wyeksportuj do zwykłego fikcyjnego pliku `proba.txt`. Zapisz jego skrót. Następnie, w próbie programowej wywołaj eksport z istniejącym **katalogiem** jako ścieżką docelową albo z nazwą w nieistniejącym katalogu nadrzędnym. Nie wymuszaj podania takiej ścieżki przez okno, które nie pozwala jej zatwierdzić.
3. Oczekuj komunikatu **Błąd eksportu** z przyczyną zapisu dla otwarcia pliku; treść przyczyny zależy od systemu. Funkcja powinna zwrócić `false`. Brak nowych danych na dysku nie jest pustym, udanym eksportem. Poprzedni `proba.txt` zachowuje skrót, a filtr i widoczny wpis pozostają dostępne.
4. Ponów eksport na nową poprawną ścieżkę. W raporcie zapisz osobno, czy aplikacja pokazała błąd oraz czy zapis do poprawnego miejsca zadziałał. Nie zaliczaj próby na podstawie samego zwrotu z okna wyboru pliku.

Izolowany odpowiednik można sprawdzić bez Biofeedbacku: otworzyć Qt `QSaveFile` na katalogu oraz na ścieżce z brakującym rodzicem; obie próby powinny się nie udać. Taka próba nie sprawdza okna komunikatu. Błąd końcowego zatwierdzenia zapisu to osobny scenariusz.
