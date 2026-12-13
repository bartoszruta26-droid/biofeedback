# Patient card menu — MENU-014

Baseline 834aacef1c80edd26819dee2f10d8950bfb4fbbb. Save after editing previously reset edit mode before validation, causing an attempted duplicate insertion. Row writes while sorting could move a partially filled row. Action availability used current row rather than actual selection.

Changes: edit uses stable chart identity; PESEL locked during edit, add/save/cancel have explicit labels and one route, selection and other patient actions locked until edit ends, row writes disable sorting and suppress partial selection notifications. ICF and CSV operations grouped by purpose; export disabled when empty. Deletion confirmation defaults to No and re-resolves chart ID before removing. Notes loaded as plain text. Offscreen test checks edit/save/cancel, sorting, selection and grouped controls.

Remaining: repository writes/deletes are asynchronous in ownership (UI signals with no acknowledgment of persistence). Version conflicts and transactional import/refresh, CSV escaping and validation, and confirmation on leaving a dirty card are separate acceptance tasks. Do not claim that a successful widget operation guarantees durable persistence.

## Klawiatura w wyszukiwaniu kartotek

Gdy kursor jest w polu wyszukiwania, **Enter** lub **F3** przechodzi do kolejnego dopasowania, a **Shift+F3** do poprzedniego. Wyszukiwanie zmienia zaznaczenie, nie ukrywa pozostałych wierszy. **Esc** czyści zapytanie i komunikat o wyniku, ale zostawia zaznaczoną kartotekę. Skrót czyszczenia działa tylko w polu wyszukiwania.

Próba bez rzeczywistych danych: w profilu testowym z dwiema fikcyjnymi kartotekami pasującymi do tego samego hasła przejdź w obie strony i naciśnij **Esc** w polu. Sprawdź, czy zapytanie i komunikat zniknęły, a zaznaczenie oraz liczba widocznych wierszy pozostały bez zmian.

## Próba klawiaturowa menu w pustej kartotece

Użyj pustego, odizolowanego profilu Desktop. Nie wczytuj żadnego pliku,
nie wybieraj pacjenta i nie podłączaj sprzętu.

1. Na karcie **Pacjenci** przejdź klawiszem **Tab** do przycisku
   **Kartoteki CSV…** i otwórz menu. Bez zaznaczenia kartoteki
   **Oceny ICF…** są niedostępne. Zanotuj, czy Tab pomija tę kontrolkę
   i czy fokus na dostępnym przycisku jest widoczny.
2. W menu **Importuj kartoteki CSV…** jest dostępne, ale
   **Eksportuj kartoteki CSV…** pozostaje nieaktywne przy pustej liście.
   Użyj strzałek i zanotuj, czy czytnik pomija niedostępną pozycję lub ją
   tak ogłasza. Nie traktuj braku możliwości eksportu jako błędu importu.
3. Otwórz okno importu z menu, po czym zamknij je przez **Anuluj**, nie
   wybierając pliku. Lista ma pozostać pusta, a eksport niedostępny.
   Zapisz, gdzie wraca fokus i czy menu CSV pozostaje osiągalne klawiaturą.

Kod [PatientTab](../../src/tab/PatientTab.cpp) i
[test przycisków karty](../../tests/patient_card_menu_regression.cpp)
potwierdzają reguły dostępności akcji. Sprawdzenie fokusu i ogłoszeń
w działającym Qt pozostaje otwarte.
