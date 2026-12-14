# Plan treningowy CSV: kolejność kolumn ma znaczenie

Import odczytuje wartości według pozycji. Zachowaj oryginalną kolejność eksportu: **Nazwa → Serie → Powtórzenia → Siła celu → Odpoczynek → Typ gry**. Program odrzuca standardową polską parę nagłówków `Powtórzenia,Serie` oraz starszą angielską `reps,series`, gdy występują w drugiej i trzeciej kolumnie w tej odwróconej kolejności. Nie jest to ogólne mapowanie kolumn po nazwie. Pozostałe historyczne nagłówki zachowują odczyt pozycyjny.

W lokalnej instancji bez sprzętu przygotuj kopię wyeksportowanego, całkowicie fikcyjnego planu, w którym liczba serii i powtórzeń się różnią. Nie uruchamiaj treningu.

1. Zamień dwie nazwy **Serie** i **Powtórzenia** w nagłówku kopii. Po imporcie oczekuj komunikatu o błędzie i zachowania bieżącego planu.
2. Przywróć nazwy i wartości do pierwotnego układu, następnie wczytaj poprawną kopię. Sprawdź wartości obu pól w edytorze, nie tylko komunikat o powodzeniu.
3. Nie traktuj braku komunikatu jako weryfikacji kolejności w starszym pliku z innymi nazwami kolumn. Porównaj taki plik z aktualnym nagłówkiem eksportu, zanim go wczytasz.

[Implementacja importu](../../src/tab/TrainingTab.cpp) odrzuca rozpoznaną zamianę przed zmianą planu. [Test regresji](../../tests/training_tab_process_restart_regression.cpp) zawiera fikcyjne przypadki obu języków oraz starszy plik pięciokolumnowy.
