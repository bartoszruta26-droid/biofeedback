# Plan treningowy CSV: kolejność kolumn ma znaczenie

Podczas importu programu pierwszy wiersz nie może być pusty, ale nazwy w nagłówku nie mapują pól. Import odczytuje wartości według ich pozycji. Zachowaj oryginalną kolejność eksportu: **Nazwa → Serie → Powtórzenia → Siła celu → Odpoczynek → Typ gry**. Zmiana podpisów nie zamienia pól, a przestawienie kolumn z dwiema poprawnymi liczbami może przejść walidację, ale zmienić plan.

W lokalnej instancji bez sprzętu przygotuj kopię wyeksportowanego, całkowicie fikcyjnego planu, w którym liczba serii i powtórzeń się różnią. Nie uruchamiaj treningu.

1. Zamień kolejność wyłącznie dwóch podpisów **Serie** i **Powtórzenia** w nagłówku. Oczekuj, że po imporcie liczby nie zamienią się w edytorze.
2. W odrębnej kopii zamień również odpowiadające im dane w wierszu. Jeśli obie wartości są poprawne dla obu pól, oczekuj zamiany liczb w edytorze, mimo poprawnego odczytu pliku. To nie jest zalecany sposób edycji. Nie zapisuj wyniku jako planu rzeczywistego.
3. Po edycji arkuszowej użyj pierwotnego układu kolumn i po imporcie porównaj te dwa pola z zamierzoną treścią, nie tylko z komunikatem o powodzeniu.

[Implementacja importu](../../src/tab/TrainingTab.cpp) pomija nazwy kolumn i przypisuje serie oraz powtórzenia z drugiego i trzeciego pola. To instrukcja do próby, nie wynik uruchomienia Qt.
