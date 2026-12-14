# Desktop: klawisze dostępu do serii i powtórzeń

Sprawdź prawą kolumnę **Konfiguracja ćwiczenia** w karcie **Trening**, w polskiej wersji aplikacji i bez aktywnej sesji. Użyj profilu testowego bez czujnika i bez rzeczywistych danych. Ta próba dotyczy przenoszenia fokusu, nie zmiany parametrów ćwiczenia.

1. Zamknij otwarte menu, przejdź do **Treningu** i ustaw fokus na innej kontrolce tej karty. Użyj klawisza dostępu z etykiety **Serie** (w polskich etykietach kodu: **S**, zwykle z Alt). Oczekuj fokusu na polu **Liczba serii**, bez otwarcia menu plików **Plan…** i bez zmiany wartości.
2. Użyj klawisza dostępu z etykiety **Powtórzenia** (w kodzie: **P**). Sprawdź, że fokus znajduje się w odrębnym polu **Powtórzenia w serii**, a wartości obu pól pozostają bez zmian. Jeżeli używasz czytnika, zapisz, czy rozróżnia wypowiadane nazwy.
3. Jeżeli litera nie przenosi fokusu, sprawdź dojście do obu pól przez Tab lub Shift+Tab. Zanotuj osobno brak widocznego podkreślenia, przejęcie klawisza przez system i brak dostępu samym Tabem.

Zapisz język, system i wersję Qt. [Kod karty](../../src/tab/TrainingTab.cpp) potwierdza odrębne kontrolki, wiązania etykiet i nazwy dostępności. To instrukcja do próby w aplikacji, nie wynik uruchomienia Qt.
