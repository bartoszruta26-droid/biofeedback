# Pomiary: ponowna kontrola przy zatwierdzaniu eksportu CSV

Eksport sprawdza stan karty zarówno przed otwarciem okna zapisu, jak i
po wybraniu pliku. Jeżeli w międzyczasie zmieni się aktywna kartoteka lub
rozpocznie się pomiar, aplikacja nie zapisuje pliku. Samo zatwierdzenie
nazwy w oknie nie potwierdza, że eksport zakończył się sukcesem.

Próby wykonuj wyłącznie w izolowanym teście, z fikcyjnym stanem karty
i atrapą okna zapisu. Nie podłączaj czujnika, nie rozpoczynaj prawdziwego
pomiaru ani nie używaj rzeczywistej kartoteki.

| Sytuacja po otwarciu okna | Czego oczekiwać |
| --- | --- |
| Atrapa zwraca pustą ścieżkę | Brak próby zapisu niezależnie od stanu karty. |
| Atrapa zwraca ścieżkę i zmienia tylko stan pomiaru | Brak wywołania eksportu. |
| Atrapa zwraca ścieżkę i zmienia tylko identyfikator testowej kartoteki | Brak wywołania eksportu. |
| Atrapa zwraca ścieżkę bez zmiany kontekstu | Wywołanie eksportu pod wybraną ścieżką w oddzielnym przebiegu kontrolnym. |

Jeśli nie masz atrapy, odnotuj te warianty jako niewykonane. Zmiana
stanu w zwykłym oknie może nie być możliwa ręcznie.

[Obsługa eksportu](../../src/tab/MeasurementTab.cpp) i [test
źródłowy](../../tests/desktop_presentation_regression.py) potwierdzają
miejsce ponownej kontroli. Nie wykonano próby w działającym Qt.
