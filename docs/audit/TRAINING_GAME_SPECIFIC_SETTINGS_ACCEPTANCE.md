# Trening: gdzie są ustawienia wybranej gry

Te pola należą do **Trening → Konfiguracja ćwiczenia**, nie do ustawień całej aplikacji. Jeśli pole znikło po zmianie pozycji na liście **Gra**, najpierw sprawdź, który tryb jest obecnie wybrany.

| Wybór gry (identyfikator w kodzie) | Oczekiwane dodatkowe pola |
|---|---|
| Sinus Force Trainer (`sin`) | Kształt fali, trudność fali i automatyczna trudność fali. |
| Funkcje mieszane (`mixed_functions`) | Trzy pola szerokości: sinus/cosinus, tangens/kotangens i trapez. |
| Kotangens (`cotangent`) | Tylko szerokość tangens/kotangens. |
| Trapez (`trapezoid`) | Tylko szerokość trapezu. |
| Reaction Force (`reaction_force`) | Trudność Reaction Force. |

Do próby wystarczy zmieniać wybór w lokalnej instancji, bez czujnika i bez uruchamiania gry lub treningu. Wybierz sinus, funkcje mieszane i kotangens, potem ponownie sinus. Po każdym przełączeniu sprawdź, że pola poprzedniej gry znikają i że wciąż można przejść klawiszem Tab do ustawień aktualnego wyboru. Nie zmieniaj wartości. Zapisz osobno brak właściwego pola i sytuację, w której widoczne pole jest niedostępne klawiaturą.

[Obsługa widoczności w kodzie](../../src/tab/TrainingTab.cpp). To instrukcja do próby w Qt, nie potwierdzenie jej wykonania.
