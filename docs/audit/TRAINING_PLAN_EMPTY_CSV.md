# Pusty plik planu CSV nie zastępuje planu treningowego

Nagłówek w pierwszym wierszu jest wymagany, ale sam nagłówek nie wystarcza do importu. Wiersze zawierające tylko odstępy są pomijane. Jeśli poza nagłówkiem nie ma żadnego ćwiczenia, importer odrzuca plik przed wyczyszczeniem bieżącego planu. Plik zero bajtów również jest odrzucany.

## Próba odbiorowa bez sprzętu

1. W lokalnym oknie treningu przygotuj fikcyjny plan z jednym rozpoznawalnym ćwiczeniem. Nie uruchamiaj treningu.
2. Spróbuj wczytać osobno trzy tymczasowe pliki: pusty, z samym nagłówkiem `name,series,reps,force,rest,game` i z takim nagłówkiem oraz wierszem zawierającym tylko spacje. Po każdej próbie oczekuj komunikatu „Nie udało się wczytać planu” i sprawdź, że nazwa i liczba ćwiczeń nie zmieniły się.
3. Jako próbę kontrolną dodaj pod tym samym nagłówkiem syntetyczny wiersz `przyklad,2,3,50,5,none`. Jeszcze raz wczytaj plik; teraz plan powinien zawierać tylko ćwiczenie `przyklad`.

[Implementacja importu](../../src/tab/TrainingTab.cpp). Opis na podstawie kodu; wykonanie kroków w prawdziwym oknie Qt pozostaje do sprawdzenia.
