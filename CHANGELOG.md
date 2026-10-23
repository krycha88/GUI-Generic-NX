# Lista zmian

## Niewydane

<!-- codex-changelog: c09a26a3d3227455e182eaa59587ce9b02047fc7..93f2121f4f5c3806d84a744de0852554179f2148 -->

Zmiany od tagu `ci-sources-NEW26.10.20.2` do commita `93f2121`.
Szkic przygotowany na podstawie różnic w kodzie; bez lokalnych zmian niezacommitowanych.

### Nowe funkcje

- Dodano obsługę licznika BL0942 na ESP8266 i ESP32, dostępną po włączeniu `SUPLA_BL0942`: napięcie, prąd, moc czynna i energia pobrana obliczana z dodatniej mocy. Piny RX/TX konfiguruje się przez funkcje GPIO. Import i eksport szablonów Tasmota zachowują wariant prędkości UART i interpretacji znaku mocy.
- Udostępniono MQTT na ESP8266 przez `SUPLA_MQTT_SETTINGS`, z połączeniem TCP lub TLS. Na tej platformie wybiera się jeden protokół: SUPLA albo MQTT; ESP32 nadal pozwala korzystać z obu równocześnie.
- Dodano wybór języka interfejsu WWW podczas kompilacji: angielski, polski, niemiecki, francuski i hiszpański (`UI_LANGUAGE=en/pl/de/fr/es`). Brakujące tłumaczenia korzystają z tekstów angielskich.
- Rozbudowano konfigurację TFT ILI9341 (`SUPLA_TFT_ILI9341`) o edytor stron: układy z 1, 2 lub 4 kafelkami, wybór źródeł danych, nazwy kafelków, kolejność i ukrywanie stron. Limit wynosi 32 strony i 32 przypisane kafelki, łącznie ze stronami ukrytymi.
- Dodano na TFT prezentację zegara, wskaźnika połączenia, połączonych pomiarów temperatury i wilgotności oraz zestawienia mocy, energii, napięcia i prądu.
- Dodano wspólny komunikat o wymaganym restarcie z przyciskiem jego wykonania na stronie głównej i stronach konfiguracji. Zapis konfiguracji GPIO, ekspanderów oraz dodawanie urządzeń i zapis lokalnych powiązań Zigbee nie wymuszają już natychmiastowego restartu.

### Poprawki

- Zigbee (`SUPLA_ZIGBEE`): dodano początkowe zapytania o temperaturę, wilgotność i stan czujników IAS po ustaleniu adresu urządzenia. Kanały temperatury i wilgotności oczekują na pierwsze wymagane odczyty przed oznaczeniem ich jako dostępne.
- Zigbee: zapisuje się zmieniony stan czujników binarnych, a poprawne odczyty liczników przywracają ich kanałom status online. Dodano okres tolerancji błędów transmisji, gdy urządzenie było niedawno widziane.
- Ekspandery I/O (`SUPLA_IO_EXPANDER`): poprawiono przydzielanie kanałów dla poszczególnych funkcji i ochronę zakresu kanałów termostatów. Nieprawidłowy zapis przywraca wcześniejszą konfigurację w pamięci; walidacja sprawdza także wymagane piny i dostępność magistrali I2C.
- Przy imporcie szablonu GPIO dodano dokładniejsze komunikaty błędów, m.in. dla niedostępnej drugiej magistrali I2C, konfliktów kanałów i nieprawidłowych przypisań pinów.
- Improv Serial wyłącza się przy konflikcie z portem lub pinami skonfigurowanego czujnika UART, umożliwiając wykorzystanie tych pinów przez czujnik. Zachowano ochronę pinów zajętych przez aktywne logowanie szeregowe.

### Konfiguracja

- Zwiększono maksymalną liczbę grup sterowania z 32 do 64, również w konfiguracji ekspanderów.
- Rozszerzono eksport JSON ekspanderów o typ przycisku, jego funkcję i obsługę trybu konfiguracji. Import akceptuje tekstowe nazwy typów i funkcji oraz dotychczasowe wartości liczbowe.
- Dodano filtrowanie nieużywanych pinów na stronie ekspanderów; pola grup dla nieprzypisanych pinów pozostają puste i wyłączone.
- W domyślnej konfiguracji `platformio.ini` włączono `SUPLA_ROLLERSHUTTER` i zmieniono oznaczenie kompilacji na `NX26.10.23`. Obsługa BL0942 pozostaje domyślnie wyłączona.

### Zmiany techniczne

- Przeniesiono teksty wielu stron interfejsu WWW do pamięci flash i dodano funkcje ich bezpośredniego wyświetlania, ograniczając zajęcie RAM przez teksty na ESP8266.
- Dodano własny komponent informacji o urządzeniu korzystający z mechanizmu tłumaczeń.

### Zmiany wymagające działania

- MQTT z weryfikacją certyfikatu brokera na ESP8266 wymaga skonfigurowania certyfikatu CA. Włączenie MQTT na tej platformie wyłącza protokół SUPLA i odwrotnie.
- Dotychczasowa konfiguracja ekranów TFT pozostaje aktywna do edycji i zapisania stron w nowym edytorze. Zapis zastępuje wcześniejsze przypisania; nie są one automatycznie konwertowane.
- Po zapisie ustawień oznaczonych komunikatem o wymaganym restarcie należy użyć wspólnego przycisku restartu, aby zastosować zmiany.

Zakres opracowania: kod projektu i konfiguracja. Pominięto szczegóły zmian w bibliotekach zewnętrznych, w tym `lib/supla-device`, oraz dodane źródła bibliotek Adafruit. Nie wykonywano kompilacji ani testów na urządzeniu.
