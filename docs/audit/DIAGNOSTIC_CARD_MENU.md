# Diagnostic card follow-up (MENU-013)
Baseline a2bc9388180f163b19e0e5d5875c3f2235387f19. The old filter dropped all nonmatching new messages and did not rebuild the existing terminal; changing the filter or autoscroll generated log noise. The export called the number of all received messages its total while including only visible messages. A queued string-based invocation targeted a method that was not registered as a Qt slot.

Changes: bounded retained history (default 1000, max 10000 entries, 4096 characters per message); filter rebuilds the visible subset without changing acquisition/logging policy; exact visible/retained counts; export explicitly means visible filtered subset, atomic file write; clear empties the retained history without self-generated messages; controls reflect whether the relevant data exist. Plain-text rendering treats log markup literally. Autoscroll and filter grouped under view settings. Runtime Qt offscreen regression covers filtering old and new messages, eviction, button state, literal markup, visible-only export, cross-thread delivery and clear. No new game changes or sensor configuration changes. Not a complete audit of diagnostic logging privacy, signal freshness, or callback lifetime.

## Licznik, eksport i czyszczenie w karcie Diagnostyka

W liczniku **Widoczne: 0 / 3** pierwsza liczba oznacza wpisy zgodne z aktywnymi filtrami, a druga liczbę wpisów w bieżącej historii karty. Pusty widok nie oznacza, że historia jest pusta.

- Aby znów zobaczyć zachowane wpisy, wyczyść tylko pole wyszukiwania i ustaw kategorię **Wszystkie**.
- **Eksportuj widok…** jest dostępne, gdy widać co najmniej jeden wpis. Plik zawiera widoczne wiadomości oraz liczbę widocznych i zachowanych wpisów. Anulowanie wyboru ścieżki nie zapisuje pliku.
- **Wyczyść logi** jest dostępne, gdy historia nie jest pusta. Usuwa całą bieżącą historię karty, również wpisy ukryte przez filtr. Nie używaj tego przycisku do zerowania wyszukiwania.

Próba bez sprzętu: na trzech fikcyjnych wpisach uzyskaj najpierw **0 / 3**, potem **2 / 3**. Sprawdź, czy eksport jest wyłączony w pierwszym stanie i czy w drugim zapisuje tylko dwa widoczne wpisy. Gdy zaznaczysz ponownie filtr dający **0 / 3**, sprawdź osobno na danych testowych, że **Wyczyść logi** zeruje także liczbę zachowanych wpisów. Oczekiwania wynikają z kodu i [testu karty Diagnostyka](../../tests/debug_tab_menu_regression.cpp); ta instrukcja nie jest wynikiem ręcznej próby Qt.

## Jak czytać `Filter: ALL` w wyeksportowanym pliku

`Filter: ALL` oznacza kategorię **Wszystkie**, nie kompletną zawartość
dziennika. Aktywne wyszukiwanie tekstowe nadal zawęża eksport. Nagłówek
nie zapisuje szukanej frazy, więc przy interpretacji pliku porównaj
`Visible messages` z `Retained messages`. Zgodne liczby oznaczają tylko,
że w chwili eksportu nie odfiltrowano żadnego zachowanego wpisu; nie
dowodzą, że plik obejmuje całą wcześniejszą historię.

Próba do wykonania: w pustym profilu testowym dodaj dwa fikcyjne wpisy
z różnymi treściami. Pozostaw kategorię **Wszystkie**, wpisz frazę pasującą
do jednego wpisu i wybierz **Eksportuj widok…** do katalogu testowego.
Oczekuj `Filter: ALL`, jednej wiadomości widocznej i dwóch zachowanych.
Zależność potwierdzono w kodzie; nie wykonano eksportu z aplikacji Qt.

## Remember autoscroll, not the current filter

The card restores the operator's previous autoscroll choice; a new profile defaults to on. Only this view preference is written to the card's per-user settings. The filter starts at All on every launch so a previous session cannot silently hide diagnostic categories. The retained buffer, exports, acquisition and log generation are unchanged. The Qt regression uses a temporary settings directory to verify that the checkbox reads and saves the preference without producing a log event.

## Filtrowanie treści i kategorii

W polu **Szukaj w treści logów** wpisz fragment komunikatu. Wielkość liter nie ma znaczenia, a spacje na początku i końcu wpisu są pomijane. Gdy wybierzesz również kategorię, widoczne są tylko komunikaty spełniające oba warunki. Puste pole tekstowe zostawia sam filtr kategorii.

**Inne** pokazuje wpisy o typie, który nie ma osobnej pozycji na liście kategorii. Nie pokazuje wpisów z nazwanych kategorii, takich jak **INFO** czy **ERROR**. Filtr treści nadal obowiązuje. Gdy szukasz wpisu o nieznanej kategorii, zacznij od **Wszystkie**, a dopiero potem zawęź wybór do **Inne**.

Scenariusz testowy: na trzech fikcyjnych wpisach o typach `INFO`, `ERROR` i `PROBA` wybierz **Inne**. Z tych trzech wpisów ma zostać widoczny tylko `PROBA`. Wpisz frazę nieobecną w jego treści: `PROBA` ma zniknąć z widoku i pojawić się ponownie po wyczyszczeniu pola. To oczekiwanie z [kodu filtra](../../src/tab/DebugTab.cpp), nie wynik próby w Qt.

Wyczyszczenie pola wyszukiwania nie kasuje dziennika. Gdy znikną wszystkie wyniki, wyczyść pole lub zmień kategorię, aby znów zobaczyć zapisane wpisy. Eksport obejmuje tylko widoczne wyniki. Filtr tekstu nie jest zapamiętywany po ponownym uruchomieniu.

## Ręczna próba: widoczność fokusu dziennika

Użyj profilu testowego bez połączenia ze sprzętem i bez rzeczywistych danych. Otwórz kartę **Diagnostyka**.

1. Przechodź między elementami klawiszem `Tab`, aż fokus znajdzie się w dzienniku. Oczekiwany wygląd: jasnoniebieska obwódka o grubości 2 px; sam dziennik pozostaje tylko do odczytu.
2. Przejdź `Tab` do następnego elementu. Obwódka dziennika powinna wrócić do ciemnej, nadal o grubości 2 px. Dziennik nie powinien zmienić rozmiaru.
3. Wróć `Shift+Tab`. Jasna obwódka powinna się ponownie pojawić. Jeśli dziennika nie da się osiągnąć klawiaturą albo obwódka nie wraca, zapisz system, wersję Qt i obserwację jako błąd.

Test Qt `debug_tab_menu_regression` sprawdza deklaracje obu obwódek w arkuszu stylów. Nie zastępuje próby przejścia klawiszami ani oceny wyglądu w rzeczywistym oknie.

## Ręczna próba: opis przewijania i stan filtrów

W profilu testowym otwórz **Diagnostykę → Ustawienia widoku logów**. Użyj wyłącznie fikcyjnych komunikatów i nie podłączaj czujnika.

1. Zatrzymaj kursor nad **Przewijaj automatycznie**. Podpowiedź ma wyjaśnić, że ustawienie przewija widok do ostatniego widocznego wpisu, nie zmieniając filtrów ani zapisu logów.
2. Przejdź do pola klawiszem Tab. Z włączonym czytnikiem ekranu sprawdź nazwę, stan zaznaczenia i dostępność opisu, niezależnie od położenia kursora. Naciśnij Spację i sprawdź zmianę stanu bez zmiany liczby wpisów. Zapisz wersję Qt i nazwę czytnika; sposób odczytania opisu zależy od konfiguracji czytnika.
3. Wyłącz przewijanie, wybierz kategorię inną niż **Wszystkie** i wpisz fikcyjną frazę. Uruchom program ponownie w tym samym profilu. Przewijanie ma pozostać wyłączone, kategoria ma wrócić do **Wszystkie**, a pole frazy ma być puste.

Zgodność właściwości podpowiedzi i opisu w teście Qt nie dowodzi, że konkretny czytnik odczytał opis. Zapisz te wyniki oddzielnie.

## Nowe wpisy po wyczyszczeniu przy zachowanym filtrze

**Wyczyść logi** opróżnia historię karty, ale nie zmienia wybranej
kategorii ani frazy wyszukiwania. Dlatego pierwsza wiadomość odebrana
po czyszczeniu może być w historii, lecz nie pojawić się na ekranie.

W odizolowanym teście z fikcyjnym dziennikiem wybierz **ERROR** i frazę
`NOWY`. Dodaj wpis testowy, aby uaktywnić polecenie czyszczenia, a następnie
użyj **Wyczyść logi**. Sprawdź **0 / 0** i zachowanie obu ustawień.
Podaj kolejno `INFO – NOWY 1`, `ERROR – STARY` oraz `ERROR – NOWY 2`
(kategoria i treść są osobnymi polami). Licznik powinien wskazać kolejno
**0 / 1**, **0 / 2** i **1 / 3**. Po przejściu na **Wszystkie** i
wyczyszczeniu frazy widać trzy nowe wpisy, nie wpis sprzed czyszczenia.

Oczekiwania zweryfikowano w [kodzie karty](../../src/tab/DebugTab.cpp).
Nie uruchamiano scenariusza w Qt, na sprzęcie ani z prawdziwymi logami.
