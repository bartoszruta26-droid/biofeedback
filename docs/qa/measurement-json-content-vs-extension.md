# Pomiary: rozszerzenie JSON nie potwierdza formatu sesji

Pozycja **Wczytaj sesję pomiarową** filtruje pliki po rozszerzeniu `.json`. To ułatwia wybór pliku, ale nie potwierdza, że jego zawartość jest sesją Biofeedbacku. Poprawna składnia JSON nie wystarcza: aplikacja sprawdza strukturę sesji przed jej dodaniem.

## Próba odrzucenia przed wczytaniem

W izolowanym pustym profilu i z fikcyjną kartoteką przygotuj trzy małe pliki:
- `niepelna.json` z poprawnym składniowo, ale pustym obiektem `{}`;
- `przerwana.json` z niezamkniętym obiektem `{"sessionId":`;
- `statystyki.json` z tekstem `Seria,Powtorzenie` w pierwszym wierszu, nie z danymi sesji.

Wybierz każdy plik z **Wczytaj sesję pomiarową**. Jeśli plik da się otworzyć i odczytać, wszystkie trzy mają wywołać komunikat **„Plik nie zawiera poprawnej struktury sesji pomiarowej. Nie zmieniono bieżących danych.”**. Oczekuj braku nowej sesji i braku komunikatu o sukcesie. Jeżeli karta ma już bieżące wyniki, to odrębna blokada zadziała wcześniej; nie resetuj niepotrzebnie takich wyników tylko po to, żeby wymusić próbę.

[Ścieżka wczytywania i walidacji](../../src/tab/MeasurementTab.cpp) rozdziela otwarcie, odczyt, kontrolę struktury i dodanie sesji. Scenariusz zweryfikowano źródłowo; nie uruchamiano Qt.
