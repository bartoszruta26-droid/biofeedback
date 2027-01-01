# Biofeedback WebUI

> 📘 Weryfikacja kodu: 2026-11-09 • Zakres: `platforms/webui/` i `src/api/HttpApiServer.cpp`.

Responsywny interfejs przeglądarkowy HTML/CSS/JavaScript. Zawiera nawigację modułową, tryb jasny/ciemny, logowanie oraz klienta wspólnego API HTTP.

## Uruchomienie interfejsu

Z katalogu głównego repozytorium:

```bash
python3 -m http.server 8080 --directory platforms/webui
```

Następnie otwórz `http://localhost:8080`. Jest to wyłącznie serwer plików statycznych WebUI; nie uruchamia backendu Biofeedback API. Samodzielny serwer API należy zbudować i uruchomić oddzielnie zgodnie z `docs/INSTALL_LINUX.md` oraz `docs/ARCHITECTURE_SHARED_DATA_SERVER.md`.

## Funkcje potwierdzone w kodzie

- Logowanie i wylogowanie przez token Bearer.
- Odczyt statusu API.
- CRUD kart pacjentów: lista, dodawanie, edycja i usuwanie.
- Odczyt archiwów pomiarów, sesji treningowych, wyników treningowych, sesji gier i wyników gier.
- Ręczne tworzenie wpisu sesji treningowej i wyniku treningu (`source_mode: manual_entry`).
- Ręczne tworzenie wpisu sesji gry i wyniku gry (`source_mode: manual_entry`).
- Kontrola wersji rekordów przy aktualizacji i usuwaniu.
- Jawne prezentowanie błędów HTTP, sieci i braku uprawnień; brak fikcyjnych danych zastępczych.

Ręczny wpis treningu lub wyniku gry jest archiwizacją danych wprowadzonych przez operatora. Nie uruchamia rzeczywistego treningu z czujnikiem ani silnika gry biofeedback.

## Jak czytać stan API w Diagnostyce

W menu **Diagnostyka** wybierz **Sprawdź API ponownie**. To sprawdza odpowiedź usługi, nie odczytuje stanu czujnika i nie uruchamia pomiaru.

| Wynik | Co oznacza |
|---|---|
| `ready` lub `ok` | Usługa zgłosiła gotowość. To nie potwierdza połączenia z czujnikiem ani dostępu do wszystkich danych. |
| **Gotowość niepotwierdzona** | Usługa odpowiedziała, ale nie zgłosiła gotowości. Nie jest to to samo co brak połączenia. |
| **Błąd HTTP**, np. **503**, lub **Odpowiedź API nieczytelna** | Serwer odpowiedział, ale kontrola nie potwierdziła stanu usługi. Przeczytaj komunikat pod wynikiem. |
| **Przekroczono czas oczekiwania na API** albo **API nieosiągalne** | W pierwszym wypadku upłynął limit oczekiwania; w drugim nie udało się potwierdzić połączenia. Możesz ponowić próbę po jej zakończeniu. |
| **Klient API niedostępny** | Nie udało się załadować klienta w przeglądarce. Przycisk nie ponowi kontroli, dopóki klient nie jest dostępny. |

**Ostatnia zakończona próba** pokazuje czas z przeglądarki, także po nieudanej kontroli. Podczas nowej próby może nadal pokazywać czas poprzedniej, a gdy klient się nie załadował, czas nie jest wyświetlany. Nie jest to czas ostatniego pomiaru ani ostatniego poprawnego połączenia.

## Gdy po zapisie nie ma potwierdzenia

Zerwane połączenie albo nieczytelna odpowiedź po wysłaniu zapisu nie
rozstrzygają, czy serwer zapisał zmianę. Nie klikaj od razu **Zapisz**
ponownie. Jeżeli masz identyfikator zmienianego rekordu, odśwież listę
i porównaj jego aktualną treść (oraz wersję, jeśli jest widoczna)
z oczekiwaną zmianą. Gdy odczyt też się nie powiedzie, zapisz wynik
jako **niepotwierdzony**, a nie „zapisano” lub „nic nie zapisano”.

Przy tworzeniu nowego wpisu brak pewnego identyfikatora lub niepełna
lista utrudniają taką weryfikację. Nie traktuj braku dopasowania
jako potwierdzenia, że można bezpiecznie utworzyć wpis ponownie.

[Lokalny test klienta](api-client.test.js) pokazuje konkretny wariant:
fikcyjna aktualizacja zostaje zapisana przez atrapę, treści odpowiedzi
nie da się odczytać, a klient wykonuje odrębny odczyt dopiero na żądanie.
Test nie obejmuje niepewnego utworzenia nowego wpisu ani rzeczywistej usługi.

## Ograniczenia integracji

- WebUI nie otwiera portu szeregowego i nie prowadzi akwizycji czujnika.
- Serwer nie udostępnia obecnie endpointów połączenia/rozłączenia urządzenia, mimo że klient JavaScript zawiera metody `connectDevice` i `disconnectDevice`.
- Klient zawiera metody subskrypcji `/ws/measurements` i `/ws/events`, ale serwer nie implementuje WebSocket ani SSE. Nie należy traktować tych metod jako działającej funkcji.
- Odczyt próbek z serwerowej akwizycji jest obecnie dostępny wyłącznie przez ograniczony endpoint HTTP `GET /api/v1/acquisition/samples`, wymagający administratora; WebUI nie ma gotowego widoku strumienia.
- Endpointy danych wymagają obecnie roli `administrator`.
- Serwer API domyślnie nasłuchuje na loopback. Wdrożenie zdalne wymaga bramy TLS/reverse proxy i odpowiedniej polityki CORS.

## Testy

Z katalogu głównego repozytorium uruchom ten sam zestaw testów Node,
który wykonuje zadanie WebUI na GitHubie:

```bash
node --test platforms/webui/api-client.test.js platforms/webui/app-history.test.js platforms/webui/app-navigation.test.js
```

- `api-client.test.js`: odpowiedzi HTTP i zachowanie klienta przy błędach.
- `app-history.test.js`: widoki historii, filtrowanie, sortowanie i stany błędów.
- `app-navigation.test.js`: nawigacja i fokus na zastępczym modelu strony.

Nie potrzebujesz przeglądarki, żywego API ani danych. Te testy nie zastępują
próby klawiatury w przeglądarce ani integracji z uruchomioną usługą.

## Próba klawiatury: przejście do treści i zwijane menu

Użyj lokalnego środowiska testowego bez prawdziwych rekordów. Otwórz moduł **Diagnostyka**. Nie zmieniaj ustawień dostępu ani danych w aplikacji.

1. W wąskim oknie znajdź klawiszem Tab przycisk **Przejdź do treści** i aktywuj go klawiszem Enter. Fokus ma przejść na nagłówek bieżącego modułu bez zmiany adresu ani modułu.
2. Otwórz zwijane menu i przenieś fokus na jedną z pozycji. Naciśnij Esc: menu ma się zamknąć, a fokus wrócić na widoczny przycisk menu. Ponownie otwórz menu i zmień szerokość okna na układ z widocznym paskiem bocznym. Fokus nie powinien zostać na ukrytym przycisku.
3. Przejdź między dwoma modułami i użyj przycisków Wstecz i Dalej przeglądarki. Sprawdź zgodność modułu z adresem, widoczność fokusu oraz to, czy następny Tab trafia do widocznej kontrolki. Zapisz przeglądarkę, szerokość okna i wynik każdego punktu.

Regresje w `app-navigation.test.js` można uruchomić poleceniem `node --test platforms/webui/app-navigation.test.js`. Symulują nawigację i fokus, ale nie zastępują powyższej próby w przeglądarce.
