# Menu i ustawienia Biofeedback Desktop

Opis klienta Qt Desktop, zweryfikowany w kodzie `main` na `24f52cb24c4d8c3e3d16951e15c29e05973854aa`. Nie dotyczy WebUI, TUI ani klienta Android. Nazwy przycisków mogą się różnić w starszych kompilacjach.

**Narzędzia** (Alt+N) pokazują polecenia otwartej karty. Po przełączeniu karty zmienia się zawartość menu. Niedostępne polecenia pozostają zablokowane podczas sesji.

Na karcie **Gry** wybierz grę i uruchom **Trening swobodny** bez tworzenia planu. Pole **Ćwiczenie** ma skrót Alt+I. Rozwiń **Parametry planu**, aby ustawić siłę, serie, powtórzenia i czas odpoczynku oraz dodać lub usunąć ćwiczenie. Zwinięcie sekcji zachowuje wartości.

| Chcę… | Gdzie szukać | Co robi ta opcja |
|---|---|---|
| Zmienić motyw lub rozmiar elementów | **Aplikacja → Ustawienia programu → Wygląd i nawigacja** | Motyw obejmuje menu, główne zakładki i pulpit. Nie zmienia kolorów wykresów ani ustawień pomiaru. W polskim oknie ustawień **Alt+R** kieruje fokus do pola rozmiaru menu i kart, a **Alt+M** do pola motywu. **Anuluj** nie zapisuje zmian. |
| Włączyć pełny ekran głównego okna | **Widok → Pełny ekran** lub **F11** | **F11** przełącza między pełnym ekranem a trybem okna. Zaznaczenie w menu pokazuje bieżący stan głównego okna. |
| Otworzyć ocenę lub historię ICF | **Pacjenci → Narzędzia** | Wybierz wcześniej pacjenta. |
| Pokazać trendy zapisanych sesji | **Pomiary → Narzędzia → Pokaż trendy** | Zaznaczenie pokazuje stan widoku. |
| Zapisać raport epizodu | **Konspekty → Narzędzia → Eksportuj raport epizodu do PDF** | Wymaga dostępnego epizodu. |
| Ponownie wyszukać urządzenia | **Pulpit → Narzędzia → Odśwież porty** | Sprawdza listę bez nawiązywania połączenia. |
| Przenieść kartoteki CSV lub usunąć pacjenta | **Pacjenci → Narzędzia** | Usuwanie dotyczy zaznaczonej kartoteki. |
| Otworzyć instrukcję, ustawienia gry lub pliki treningu | **Gry → Narzędzia** | Dostępne są też import i eksport planu oraz osobny eksport wyników. |
| Zresetować sesję | **Pomiary → Narzędzia → Resetuj sesję pomiarową…** | Operacja dotyczy bieżącej sesji. |
| Zobaczyć stan profilu kalibracji | **Pomiary → Narzędzia → Szczegóły profilu kalibracji…** | Pokazuje wynik ostatniego wczytania. Nie wczytuje ponownie pliku i nie potwierdza dokładności czujnika. |
| Wczytać plik pomiaru | **Pomiary → Narzędzia → Wczytaj statystyki CSV…** albo **Wczytaj sesję JSON…** | Zatrzymaj pomiar, zapisz potrzebne wyniki i jawnie zresetuj bieżącą sesję. Import nie zastępuje istniejących danych. CSV i JSON mają odrębne polecenia. |
| Przywrócić wygląd wykresu konspektu | **Konspekty → Narzędzia → Przywróć domyślny widok wykresu** | Przywraca siatkę, etykiety i autoskalowanie, nie usuwa próbek i nie zmienia okna bufora. |
| Zmienić okno bufora konspektu | **Konspekty → Wykres → Okno bufora** | Dostępne poza sesją, gdy wykres nie zawiera próbek. **Narzędzia → Eksport przebiegu CSV…** zapisuje próbki z bufora, nie całą sesję. |
| Przejść klawiaturą do filtra logów | **Diagnostyka → Filtr wpisów** lub **Alt+F** w otwartej karcie | Skrót przenosi fokus na listę. Nie zmienia obserwowanego poziomu wpisów ani nie czyści historii. |
| Wyeksportować lub wyczyścić logi | **Diagnostyka → Narzędzia → Eksportuj widok…** albo **Wyczyść wszystkie logi** | Eksport obejmuje wpisy widoczne po filtrowaniu. Czyszczenie usuwa historię tej karty, także wpisy ukryte przez filtr oraz starsze komunikaty oczekujące na wyświetlenie. Nie zatrzymuje napływu nowych wpisów i nie usuwa wcześniej zapisanych plików eksportu. |
| Zatrzymać automatyczne przewijanie logów | **Diagnostyka → Ustawienia widoku logów → Przewijaj automatycznie** | Odznacz, aby program nie przewijał listy automatycznie na koniec. Program zapamiętuje przewijanie dla bieżącego użytkownika; w nowym profilu jest włączone. Filtr po ponownym uruchomieniu zaczyna od **Wszystkie**. |
| Sprawdzić, kiedy program otrzymał dane | **Diagnostyka → Status Arduino Nano z HX711 → Ostatnie dane** | To czas odebrania ostatniej poprawnej próbki wyświetlonej w karcie, podany jako godzina lokalna. Samo odświeżenie ekranu go nie zmienia. Pole pokazuje `---` po rozłączeniu. |


### Wczytywanie pomiarów

CSV odtwarza statystyki powtórzeń (do 3 serii po 8 powtórzeń), bez tworzenia fikcyjnego przebiegu surowych próbek. JSON wczytuje sesję z zapisanymi próbkami lub statystykami. Oba formaty wymagają zgodnego identyfikatora bieżącej kartoteki i poprawnej struktury. Nie wybierają innego pacjenta automatycznie. Jeśli sesja zawiera dane, najpierw je zapisz i użyj resetu. Niepoprawny plik nie zastępuje bieżących danych.

### Jak czytać czas odbioru

Gdy **Diagnostyka** jest ukryta, karta nie odświeża widoku. Po powrocie może pokazać najnowszą oczekującą próbkę wraz z jej wcześniejszym czasem odbioru, a nie czasem ponownego otwarcia karty. Ten czas nie pochodzi z zegara urządzenia i nie potwierdza, że dane nadal napływają.

### Dlaczego zakładka bywa niedostępna?

Moduły wybiera się na głównym pasku zakładek; **Pulpit** nie ma osobnych skrótów do tych modułów. Dostępność zakładek zależy od stanu sesji:

| Stan sesji | Dostępność zakładek |
|---|---|
| Trwa pomiar | **Pacjenci**, **Gry** |
| Trwa trening albo jest wstrzymany | **Pacjenci**, **Pomiary** |
| Nie trwa pomiar ani trening | **Pacjenci**, **Pomiary** i **Gry** znów są dostępne |

Wstrzymanie treningu nie kończy sesji i nie odblokowuje **Pomiarów**. Aby otworzyć zablokowaną kartę, zakończ trening albo pomiar w jego własnej karcie. Nie trzeba restartować programu.

### Informacje o aplikacji i zakończenie pracy

* **Pomoc → O aplikacji** pokazuje numer wersji. To okno informacji, nie instrukcja obsługi. Qt przypisuje mu standardowy skrót pomocy. Jeśli skrót nie działa w danym środowisku pulpitu, wybierz polecenie z menu.
* **Aplikacja → Zakończ** zamyka główne okno tak samo jak przycisk zamknięcia okna. Gdy trwa pomiar, trening (również wstrzymany) lub sesja konspektu, program prosi o potwierdzenie. Domyślne **Nie** pozostawia aplikację otwartą; samo wywołanie polecenia nie kończy sesji. Standardowy skrót zakończenia zależy od platformy i może być niedostępny.

**Próba bez sprzętu i danych:** otwórz **O aplikacji** z menu, zamknij okno informacji i sprawdź, czy nadal jesteś w głównym oknie. W osobnym uruchomieniu bez aktywnej sesji wybierz **Zakończ** z menu. Okno ma się zamknąć bez pytania o przerwanie sesji. Sprawdzenie dialogu przy aktywnej sesji należy do odrębnej próby z symulowanym stanem; brak sesji nie sprawdza tej ścieżki.

## Kontrola po zmianie menu

1. W testowym profilu otwórz polskie **Ustawienia programu**. Sprawdź kolejno **Alt+R** i **Alt+M**: każdy skrót powinien przenieść fokus do właściwego pola, nie zmieniając wyboru. Zmień motyw i kliknij **Anuluj**. Po ponownym otwarciu poprzedni wybór powinien pozostać bez zmian.
2. Przejdź do karty **Pomiary** i sprawdź, czy menu **Narzędzia** wyraźnie odróżnia CSV od JSON. Nie używaj rzeczywistych danych.
3. Otwórz **Diagnostykę** z fikcyjnymi wpisami. Naciśnij **Alt+F**: fokus powinien przejść do listy **Filtr wpisów** bez zmiany wybranej opcji. Dopiero zmiana opcji na liście powinna zmienić liczbę widocznych wpisów, nie liczbę wszystkich zachowanych wpisów.
4. W testowym profilu odznacz **Przewijaj automatycznie**, ustaw filtr inny niż **Wszystkie** i zamknij program. Po ponownym uruchomieniu pole przewijania powinno pozostać odznaczone, a filtr powrócić do **Wszystkie**.

5. W testowej instancji z atrapami stanów sprawdź dostępność głównych zakładek podczas pomiaru, treningu, pauzy i po zakończeniu sesji. Porównaj stan paska z tabelą powyżej. Nie uruchamiaj rzeczywistego pomiaru ani treningu.

6. W głównym oknie naciśnij **F11** bez wcześniejszego otwierania menu. Otwórz **Widok** i sprawdź zaznaczenie **Pełny ekran**. Zamknij menu i naciśnij **F11** ponownie: okno ma wrócić do zwykłego trybu, a zaznaczenie zniknąć. Jeśli środowisko potrafi zakończyć pełny ekran własnym poleceniem, sprawdź też, czy po takim wyjściu kolejny **F11** znów go włącza.

7. W testowej instancji z fikcyjnymi wpisami przełącz filtr i kliknij **Wyczyść logi**. Wróć do **Wszystkie**: wcześniejsze wpisy nie powinny wrócić. Dodaj nowy wpis testowy; powinien pojawić się na liście bez restartu.

To scenariusze do wykonania na testowej instancji, nie deklaracja przejścia testu na pulpicie. Zobacz też [audyt menu Desktop](audit/DESKTOP_MENU_MODERNIZATION.md) i [opis karty diagnostyki](audit/DIAGNOSTIC_CARD_MENU.md).

### Który skrót sprawdzić, gdy ustawienia nie reagują?

**U** wybiera ustawienia z rozwiniętego menu **Aplikacja** w polskim
interfejsie. **Alt+R** i **Alt+M** służą do zmiany fokusu w otwartych ustawieniach;
ich obsługa zależy również od konfiguracji pulpitu. Gdy **U**
nie działa, porównaj je z wyborem tej samej pozycji strzałkami i Enterem.
Jeżeli ustawienia już się otworzyły, sprawdź osobno przeniesienie fokusu
w oknie oraz zachowanie **Esc** na rozwiniętej liście motywów.

Próby: [litery w menu Aplikacja](audit/DESKTOP_APPLICATION_MENU_MNEMONICS_ACCEPTANCE.md)
i [Esc na liście i w oknie ustawień](audit/DESKTOP_SETTINGS_ESCAPE_LEVELS_ACCEPTANCE.md).

### Trzy osobne próby zamykania

- **Esc na liście lub w ustawieniach:** najpierw sprawdź listę, potem okno. [Próba dwóch poziomów Esc](audit/DESKTOP_SETTINGS_ESCAPE_LEVELS_ACCEPTANCE.md).
- **Zamknięcie głównego okna z niezapisanym szkicem:** sprawdź, czy rezygnacja z zamknięcia zachowuje szkic. [Próba ochrony szkicu](audit/DESKTOP_WINDOW_DRAFT_CLOSE_ACCEPTANCE.md).
- **Zakończenie programu przy wstrzymanym treningu:** pauza nie oznacza zakończenia sesji. [Próba wyjścia przy pauzie](audit/DESKTOP_QUIT_PAUSED_TRAINING_ACCEPTANCE.md).

Zaliczenie jednej próby nie potwierdza pozostałych. To scenariusze dla klienta Qt, nie dla WebUI ani TUI.
