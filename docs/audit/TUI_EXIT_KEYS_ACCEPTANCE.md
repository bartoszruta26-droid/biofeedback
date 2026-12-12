# TUI: próba klawiszy wyjścia

To procedura dla lokalnej instancji testowej. Nie podłączaj urządzenia i nie
używaj danych z pomiarów ani rzeczywistej usługi. Ścieżkę błędu zapisu sprawdzaj
tylko z atrapą klienta i fikcyjną sesją przygotowaną przez test.

| Stan wejściowy | Klawisze | Oczekiwany wynik |
| --- | --- | --- |
| Nic nie oczekuje na zapis ani odrzucenie | **X**, następnie **Q** | X niczego nie zamyka. Q kończy proces kodem sukcesu. |
| Nic nie oczekuje na zapis ani odrzucenie, osobne uruchomienie | **Esc** | Ten sam wynik co po Q. |
| Atrapa zgłasza nieudany zapis fikcyjnej sesji | **Q**, następnie **X** | Q zostawia program otwarty z komunikatem o niezapisanych danych. Pierwsze X pokazuje ostrzeżenie, ale nie kończy procesu. |
| Nadal nieudany zapis po pierwszym X | **Q**, następnie **X** | Q ponawia ścieżkę wyjścia i cofa rozpoczęte potwierdzenie. Kolejne X jest pierwszym potwierdzeniem, nie wymuszonym wyjściem. |
| Oddzielny przebieg z tą samą atrapą i nieudanym zapisem | **Q**, następnie **X**, **X** | Proces kończy się kodem błędu i zgłasza świadome porzucenie fikcyjnych danych. |

Zapisz osobno komunikat, stan procesu i kod wyjścia. Jeśli nie ma atrapy,
pomiń przypadki błędu zapisu zamiast tworzyć rzeczywiste dane.
Podstawa: [obsługa klawiszy w TUI](../../src/tui/main.cpp). Tych prób
nie wykonano w działającym terminalu.
