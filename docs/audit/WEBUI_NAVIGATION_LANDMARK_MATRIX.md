# WebUI: dwa obszary nawigacji z czytnikiem ekranu

Próba odbioru na lokalnym Pulpicie z fikcyjnymi danymi. Otwórz listę punktów orientacyjnych czytnika i zanotuj faktycznie ogłoszone nazwy. Sprawdź każdy wariant osobno; nazwa przycisku **Menu nawigacji** nie jest nazwą otwieranego regionu.

| Widok Pulpitu | Obszary nawigacji oczekiwane w drzewie dostępności |
|---|---|
| Szeroki, bez przycisku kompaktowego | **Nawigacja główna** jest dostępna; panel **Moduły systemu** pozostaje ukryty. |
| Kompaktowy, menu zamknięte | **Moduły systemu** zawierają skróty Pulpitu; zamknięta **Nawigacja główna** nie powinna pojawiać się jako aktywny region. |
| Kompaktowy, menu otwarte | Sprawdź, czy da się rozróżnić **Nawigację główną** i **Moduły systemu** po nazwie. Samo otwarcie menu nie jest zmianą modułu; Pulpit pozostaje otwarty. |

W kompaktowym widoku przejdź do **Diagnostyki** i sprawdź, czy region skrótów Pulpitu nie pozostaje na liście po opuszczeniu tej strony. Zapisz szerokość w pikselach CSS, przeglądarkę oraz nazwę i wersję czytnika. Oddziel widoczność na ekranie od tego, co odczytał czytnik.

[HTML](../../platforms/webui/index.html) definiuje nazwy nawigacji, a [CSS](../../platforms/webui/styles.css) przełącza ich widoczność. To oczekiwania do ręcznej próby, nie wynik uruchomienia czytnika.
