# Trening: dostępność menu Plan po odtworzeniu sesji

Ta próba wymaga lokalnej konfiguracji testowej z syntetycznym punktem kontrolnym sesji. Nie podłączaj czujnika, nie używaj rzeczywistej kartoteki i nie rozpoczynaj treningu. Bez punktu kontrolnego ze stanu testowego odnotuj „nie wykonano”, zamiast symulować to kliknięciem **Start**.

| Stan | Co sprawdzić w karcie Trening |
|---|---|
| Program uruchomiony bez odzyskanej sesji | **Plan…** jest dostępny i pokazuje wczytanie oraz eksport planu. Otwórz tylko menu, nie wybieraj pliku. |
| Program przywrócił wstrzymaną sesję z fikcyjnego punktu kontrolnego | **Plan…** jest nieaktywny razem z konfiguracją ćwiczeń. Próba nawigacji klawiaturą nie może otworzyć wyboru pliku poprzez wyłączony przycisk. Osobny przycisk zapisu wyników także pozostaje wyłączony. |
| Zakończono izolowaną fikcyjną sesję | **Plan…** znów może udostępnić dwie operacje. Ponowne otwarcie menu bez wyboru akcji nie wykonuje importu ani eksportu. |

Zanotuj trzy stany osobno. [Test relacji widżetów](../../tests/training_tab_process_restart_regression.cpp) sprawdza m.in. skutek ręcznego wyłączenia grupy ustawień. To nie to samo co ręczna próba po odtworzeniu kompletnej sesji. [Kod odzyskiwania](../../src/tab/TrainingTab.cpp) wyłącza grupę i przycisk wyników oddzielnie. Ten dokument nie potwierdza wykonania próby okienkowej.
