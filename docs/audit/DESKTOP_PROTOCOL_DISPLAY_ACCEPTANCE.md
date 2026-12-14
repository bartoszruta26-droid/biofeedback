# Desktop: odróżnij stałą protokołu od ustawienia portów

W lokalnym testowym profilu bez urządzenia otwórz **Aplikacja → Ustawienia programu**
i znajdź grupę **Urządzenia i komunikacja**. Nie otwieraj portu ani nie uruchamiaj
pomiaru. Nie trzeba zmieniać ani zapisywać ustawień.

| Element | Próba i oczekiwany wynik |
| --- | --- |
| **Automatycznie odświeżaj porty USB** | Sprawdź, że klawisz Tab pozwala osiągnąć pole wyboru. To ustawienie sposobu odświeżania listy, nie konfiguracja transmisji ani polecenie połączenia. |
| **Szybkość protokołu urządzenia: … baud (stała)** | Odczytaj informację o stałej wartości. Etykieta może przyjąć fokus przez Tab, by można było zaznaczyć i skopiować tekst klawiaturą. Zatrzymanie fokusu nie oznacza, że pole jest edytowalne. Jeśli używasz czytnika, zanotuj ogłoszoną rolę i treść zamiast zakładać, że kontrolka pojawi się na liście pól edycyjnych. |

Zakończ przez **Anuluj**. Zanotuj oddzielnie widoczność etykiety, kolejność
fokusu i ewentualny odczyt czytnika. Wyświetlona liczba pochodzi ze stałej
programu i nie potwierdza szybkości negocjowanej z urządzeniem.

Podstawa: [tworzenie okna ustawień](../../src/gui/MainWindow.cpp) rozdziela
`QCheckBox` od `QLabel`, która korzysta z `DefaultBaudRate`.
Procedurę porównano ze źródłem; nie sprawdzano jej w działającym Qt.
