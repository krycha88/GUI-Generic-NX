# Analiza połączenia Template Tasmota, Update i Backup

## Cel i zakres analizy

Ocena, czy trzy oddzielne strony panelu WWW warto zastąpić jedną pozycją na stronie głównej, zawierającą osobne sekcje dla:

- Template Tasmota,
- aktualizacji firmware,
- kopii zapasowej i przywracania konfiguracji.

Analiza obejmuje bieżący układ UI, routing HTTP, warunki kompilacji, ryzyko operacji oraz koszt proponowanej zmiany. Kod nie został zmodyfikowany.

## Stan obecny

| Funkcja | Przycisk / URL | Warunek kompilacji | Formularz lub akcja |
|---|---|---|---|
| Template Tasmota | `Template Tasmota`, `/template` | zawsze tworzona | `POST /template` |
| Update | `UPDATE`, `/update` | `SUPLA_HTTP_UPDATE` | `POST /ota/check`, `POST /ota/update`, upload do `POST /update` |
| Backup | `BACKUP`, `/backup` | `SUPLA_BACKUP` | `GET /backup/download`, upload do `POST /backup/restore` |

Każda funkcja jest osobnym `CustomHtmlElement` z własnym URL i generuje własny przycisk w sekcji `HTML_SECTION_BUTTON_AFTER`.

`EspWebServerAuth::start()` przechodzi po rejestrze elementów i wywołuje `addPage()` dla każdego URL. `addPage()` rejestruje osobne handlery GET i POST oraz renderuje wyłącznie `sendCustom()` wskazanego elementu.

Wniosek techniczny: nie można bezpiecznie połączyć stron przez przypisanie tego samego URL do trzech istniejących elementów, ponieważ zostałyby zarejestrowane konkurujące handlery dla tej samej ścieżki.

## Ocena UX

### Korzyści jednej zakładki

- Strona główna traci dwa przyciski, więc panel jest krótszy i czytelniejszy.
- Wszystkie operacje administracyjne są w jednym miejscu.
- Backup jest naturalnym krokiem przed aktualizacją firmware, więc ich sąsiedztwo wspiera bezpieczny przepływ pracy.
- Osobne sekcje są zgodne z regułą projektu dotyczącą grupowania różnych odpowiedzialności na jednej stronie.
- Funkcje wyłączone flagą kompilacji mogą być całkowicie pomijane bez pozostawiania pustych sekcji.

### Wady i ryzyka

- Template Tasmota nie jest typową konserwacją: zmienia mapowanie GPIO i kanałów, dlatego semantycznie bliżej mu do zaawansowanej konfiguracji urządzenia niż do Update/Backup.
- Wszystkie trzy operacje mają istotne skutki: import szablonu zmienia kanały, restore zastępuje konfigurację, a update zapisuje firmware. Umieszczenie ich na jednej długiej stronie bez wyraźnego podziału zwiększa ryzyko pomyłki.
- Połączenie całej zawartości zwiększy rozmiar jednorazowo generowanej odpowiedzi HTML i liczbę kontrolek widocznych naraz; na ESP8266 lepsze są sekcje zwijane lub nawigacja wewnętrzna niż jedna stale rozwinięta strona.
- Istniejące formularze mają różne typy kodowania i osobne endpointy. Próba stworzenia jednego wspólnego formularza byłaby błędna; sekcje muszą zachować niezależne formularze.
- Redirecty i komunikaty po operacji wskazują dziś `/template`, `/update` lub `/backup`; przy nowym URL trzeba je ujednolicić albo zachować stare URL jako kompatybilne aliasy.

## Rozważane warianty

### A. Pozostawienie trzech stron

Najmniejsze ryzyko i brak pracy, ale nadal trzy równorzędne przyciski dla funkcji używanych sporadycznie.

### B. Połączenie tylko Update i Backup

Najlepsza spójność semantyczna: obie funkcje dotyczą utrzymania urządzenia, a wykonanie backupu przed update jest naturalne. Template pozostaje w konfiguracji sprzętowej.

### C. Jedna strona „Narzędzia” z trzema sekcjami

Najlepiej upraszcza stronę główną. Jest uzasadniona, jeżeli celem nadrzędnym jest ograniczenie liczby przycisków, a sekcja Template zostanie jednoznacznie opisana jako zaawansowana konfiguracja sprzętowa.

## Rekomendacja

Rekomendowany jest wariant C: jeden przycisk **NARZĘDZIA** prowadzący do jednej strony, ale z trzema wyraźnie oddzielonymi, najlepiej zwijanymi sekcjami:

1. **Template Tasmota** — import i podgląd bieżącego szablonu.
2. **Backup / Restore** — umieszczony przed aktualizacją, aby promować wykonanie kopii.
3. **Firmware Update** — aktualizacja online i ręczna.

Uzasadnienie: wszystkie trzy funkcje są zaawansowane i używane sporadycznie, więc nie powinny zajmować trzech równorzędnych pozycji na głównym ekranie. Rozdział na sekcje zachowuje granice odpowiedzialności. Jeśli „zakładka” ma oznaczać stronę bez zwijania i bez nawigacji wewnętrznej, lepszy jest wariant B.

## Zalecany projekt techniczny

- Dodać jeden element-kontener strony, np. `/tools`, odpowiedzialny za przycisk i renderowanie sekcji.
- Nie rejestrować osobnych przycisków istniejących elementów na stronie głównej.
- Zachować istniejące endpointy operacyjne (`/template`, `/ota/*`, `/update`, `/backup/*`) albo przekierować stare GET-y do `/tools`, aby nie psuć zakładek użytkowników.
- Zachować osobne formularze i właściwe `enctype="multipart/form-data"` dla uploadu firmware i backupu.
- Renderować Backup wyłącznie przy `SUPLA_BACKUP`, a Update wyłącznie przy `SUPLA_HTTP_UPDATE`; wyłączenie flagi musi usuwać sekcję, endpointy i kod wykonawczy.
- Nie dodawać nowej konfiguracji trwałej: zmiana UI nie wymaga nowych kluczy ani zmian backup/restore.
- Nie tworzyć jednego wspólnego przycisku Save; te operacje są niezależne i część z nich natychmiast restartuje urządzenie.
- Dodać potwierdzenie dla Restore i właściwe ostrzeżenia przy imporcie Template oraz aktualizacji firmware.

Najmniejsza bezpieczna implementacja wymaga albo wydzielenia metod renderujących sekcje z trzech klas, albo utworzenia kontenera wywołującego ich renderowanie bez ponownej rejestracji stron. Pierwsza opcja jest czytelniejsza, lecz trzeba oddzielić rolę „pozycji menu” od roli „renderera sekcji”, aby uniknąć duplikacji i konfliktów URL.

## Zasięg wpływu

Ryzyko wdrożenia: **średnie**.

Obszary wymagające sprawdzenia:

- rejestracja handlerów w `EspWebServerAuth::start()` i brak duplikatów URL,
- autoryzacja każdego endpointu,
- redirect po Template, Restore, update online i uploadzie firmware,
- poprawne ukrywanie sekcji przy każdej kombinacji flag `SUPLA_HTTP_UPDATE` i `SUPLA_BACKUP`,
- rozmiar strony i zachowanie na ESP8266,
- brak zagnieżdżonych formularzy HTML,
- działanie starego `/template`, `/update` i `/backup` albo świadome przekierowanie.

## Kryteria sukcesu

- Na stronie głównej występuje jeden przycisk zamiast trzech.
- Strona narzędzi pokazuje tylko funkcje włączone w kompilacji.
- Każda operacja zachowuje dotychczasowe działanie i autoryzację.
- Formularze uploadu działają niezależnie.
- Po każdej operacji użytkownik wraca do właściwej sekcji strony narzędzi.
- Nie powstają nowe klucze konfiguracji ani dodatkowe zużycie pamięci trwałej.

## Rekomendowane kolejne kroki

1. Ustalić nazwę przycisku i URL (`NARZĘDZIA` / `/tools` albo `SYSTEM` / `/system`).
2. Wdrożyć kontener strony z trzema sekcjami bez zmiany logiki operacyjnej.
3. Zachować kompatybilne przekierowania ze starych URL.
4. Sprawdzić wariant ESP8266 z obiema flagami oraz każdy wariant z jedną flagą wyłączoną.
5. Zweryfikować ręcznie wszystkie sześć ścieżek: import Template, download Backup, restore Backup, check Update, online Update i manual Update.

## Werdykt

Połączenie jest korzystne dla nawigacji, pod warunkiem zastosowania jednej strony-kontenera z niezależnymi sekcjami i formularzami. Największe ryzyko nie leży w HTML, lecz w routingu: obecny model `CustomHtmlElement` zakłada jeden element na jeden URL, więc zmiana wymaga jawnej kompozycji, a nie współdzielenia ścieżki przez istniejące klasy.
