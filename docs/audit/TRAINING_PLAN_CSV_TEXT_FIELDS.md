# Plan treningowy CSV: przecinek i cudzysłów w nazwie

Jeśli edytujesz wyeksportowany plan w arkuszu, pracuj na kopii. Przy
zapisie użyj kodowania UTF-8 oraz przecinka jako separatora pól. Nie
zamieniaj przecinków wewnątrz nazw: są częścią tekstu, gdy cała nazwa
jest ujęta w znaki `"`. Zapisz cudzysłów w nazwie podwójnie.

Przykład samego pierwszego pola, nie pełnego wiersza: nazwa
`Ćwiczenie, "A"` ma postać `"Ćwiczenie, ""A"""` w pliku. Taki zapis nie
dodaje kolejnej kolumny. Każde ćwiczenie musi zajmować jeden fizyczny
wiersz; cudzysłów nie pozwala tu zachować znaku nowej linii w nazwie.

Próba tylko na fikcyjnym planie, bez sprzętu i uruchamiania treningu:
zmień nazwę jednego ćwiczenia na tę z przykładu, zachowując pozostałe
pola z poprawnego eksportu. Po imporcie sprawdź nazwę i liczbę pozycji.
W oddzielnej kopii usuń otaczające cudzysłowy, zostawiając przecinek
w nazwie. Oczekuj odrzucenia wadliwego pliku bez zastąpienia planu.

[Kod eksportera i importera](../../src/tab/TrainingTab.cpp) potwierdza
kodowanie, delimitery i walidację przed zmianą planu. Nie uruchamiano
próby w Qt ani w zewnętrznym arkuszu.
