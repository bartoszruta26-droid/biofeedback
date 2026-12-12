# Desktop: odświeżanie listy portów bez przypadkowego wyboru

Próba tylko na fikcyjnych listach portów. Użyj izolowanej konfiguracji
testowej z kontrolowanym wynikiem skanowania albo odtwórz kroki w teście
`device_port_controls_regression`. Nie podłączaj czujnika i nie naciskaj
**Połącz**.

| Krok | Co sprawdzić |
| --- | --- |
| Na **Pulpicie** odśwież listę przy pustym wyniku. | Lista sygnalizuje brak portów, **Połącz** jest nieaktywne. |
| Zwróć `port-b`, `port-a`, powtórzony `port-b` i pustą nazwę. | Lista zawiera dwa niepowtarzające się porty; żaden nie jest automatycznie wybrany. |
| Wybierz `port-b` i odśwież listę, gdy nadal jest dostępny. | Wybrany pozostaje `port-b`, bez sygnału niezamierzonej zmiany wyboru. |
| Odśwież ponownie, tym razem zwracając tylko `port-c`. | Pole wraca do **Wybierz port**. Nie przechodzi automatycznie na `port-c`, a **Połącz** jest nieaktywne. |

Zanotuj oddzielnie listę dostępnych portów, bieżący wybór i dostępność
przycisku. Gotowość przycisku nie oznacza nawiązania połączenia. Zachowanie
porównano z kodem zestawu testowego; Qt ani sprzętu w tym przebiegu nie
uruchamiano.
