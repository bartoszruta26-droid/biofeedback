# WebUI: motyw przy niedostępnym magazynie preferencji

Ten scenariusz bada wygląd i zachowanie interfejsu po błędzie odczytu
lub zapisu preferencji. Nie sprawdza synchronizacji między kartami.
W lokalnej instancji testowej użyj atrapy magazynu, która zgłasza błąd
wyłącznie dla preferencji motywu. Nie zmieniaj ustawień bezpieczeństwa
użytkowej przeglądarki ani konfiguracji dostępu do aplikacji.

| Wariant | Oczekiwany wynik |
| --- | --- |
| Odczyt preferencji nie działa przy wejściu w widok. | Strona pozostaje używalna, a tekst w Ustawieniach i stan przełącznika odpowiadają faktycznie wyświetlanemu motywowi. |
| Odczyt działa, ale testowy zapis kończy się błędem. Przełącz motyw klawiaturą. | Bieżący widok przechodzi na nowy motyw. Stan przełącznika i tekst w Ustawieniach zmieniają się zgodnie z nim. Fokus nie opuszcza przełącznika tylko z powodu błędu zapisu. |
| Po nieudanym zapisie odśwież stronę w tej samej atrapie. | Strona może wrócić do wcześniej zapisanej wartości. Zmiana wyglądu przed odświeżeniem nie jest potwierdzeniem zapisu na później. |

Zanotuj każdą obserwację oddzielnie. Braku zmiany po odświeżeniu nie
traktuj jako obejścia błędu, jeżeli atrapa nie potwierdziła zapisu.

[Kod przełącznika](../../platforms/webui/app.js) i
[regresja z atrapą](../../platforms/webui/app-navigation.test.js).
Instrukcję sprawdzono z kodem; próby nie wykonano w przeglądarce.
