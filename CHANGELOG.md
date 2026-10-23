# Lista zmian

## NX26.10.23.1

<!-- codex-changelog: 078055f749afb05adc54904088ed0b90cfb8f779..ca782670634a2cdfce5bcc45d1ac74ad951b0be9 -->

### Zmiany techniczne

- Zmieniono oznaczenie kompilacji `BUILD_VERSION` z `NX26.10.23` na `NX26.10.23.1`. W tym zakresie nie zmieniono działania firmware.

## NX26.10.23

<!-- codex-changelog: c09a26a3d3227455e182eaa59587ce9b02047fc7..f1eaabab1e312dd56fcb6d73d622a360f6541bfb -->

Zmiany od tagu `ci-sources-NEW26.10.20.2` do commita `f1eaabab`.
Opis przygotowany na podstawie różnic w kodzie, obejmujący zmiany zapisane w commicie `f1eaabab`.

### Nowe funkcje

- Dodano obsługę licznika BL0942 na ESP8266 i ESP32, dostępną po włączeniu `SUPLA_BL0942`: napięcie, prąd, moc czynna i energia pobrana obliczana z dodatniej mocy. Piny RX/TX konfiguruje się przez funkcje GPIO. Import i eksport szablonów Tasmota zachowują wariant prędkości UART i interpretacji znaku mocy.
- Udostępniono MQTT na ESP8266 przez `SUPLA_MQTT_SETTINGS`, z połączeniem TCP lub TLS. Na tej platformie wybiera się jeden protokół: SUPLA albo MQTT; ESP32 nadal pozwala korzystać z obu równocześnie.
- Dodano wybór języka interfejsu WWW podczas kompilacji: angielski, polski, niemiecki, francuski i hiszpański (`UI_LANGUAGE=en/pl/de/fr/es`). Brakujące tłumaczenia korzystają z tekstów angielskich.
- Rozbudowano konfigurację TFT ILI9341 (`SUPLA_TFT_ILI9341`) o edytor stron: układy z 1, 2 lub 4 kafelkami, wybór źródeł danych, nazwy kafelków, kolejność i ukrywanie stron. Limit wynosi 32 strony i 32 przypisane kafelki, łącznie ze stronami ukrytymi.
- Dodano na TFT prezentację zegara, wskaźnika połączenia, połączonych pomiarów temperatury i wilgotności oraz zestawienia mocy, energii, napięcia i prądu.
- Dodano wspólny komunikat o wymaganym restarcie z przyciskiem jego wykonania na stronie głównej i stronach konfiguracji. Zapis konfiguracji GPIO, ekspanderów oraz dodawanie urządzeń i zapis lokalnych powiązań Zigbee nie wymuszają już natychmiastowego restartu.

### Poprawki

- TFT ILI9341: zwiększono miejsce na wartości liczników i oddzielono ich jednostki od liczb. W układach dwóch i czterech kafelków jednostki osobnych pomiarów są pod wartościami, a grupowane W/V/A korzystają ze wspólnego rozmiaru fontu. Brak danych oznaczany jest przez `--`, a komunikat offline ma mniejszą czcionkę; fonty są dobierane bez skalowania.
- Poprawiono przydzielanie kanałów dla grup sterowania i walidację ekspanderów, uwzględniając całe zakresy zarezerwowane przez urządzenia wielokanałowe. Wielokanałowe czujniki temperatury mogą korzystać z wolnego ciągłego zakresu także poza podstawowymi pulami, a przydział ekspanderów wykorzystuje wspólne sprawdzanie dostępności kanałów.
- Zigbee (`SUPLA_ZIGBEE`): dodano początkowe zapytania o temperaturę, wilgotność i stan czujników IAS po ustaleniu adresu urządzenia. Kanały temperatury i wilgotności oczekują na pierwsze wymagane odczyty przed oznaczeniem ich jako dostępne.
- Zigbee: zapisuje się zmieniony stan czujników binarnych, a poprawne odczyty liczników przywracają ich kanałom status online. Dodano okres tolerancji błędów transmisji, gdy urządzenie było niedawno widziane.
- Ekspandery I/O (`SUPLA_IO_EXPANDER`): poprawiono przydzielanie kanałów dla poszczególnych funkcji i ochronę zakresu kanałów termostatów. Nieprawidłowy zapis przywraca wcześniejszą konfigurację w pamięci; walidacja sprawdza także wymagane piny i dostępność magistrali I2C.
- Przy imporcie szablonu GPIO dodano dokładniejsze komunikaty błędów, m.in. dla niedostępnej drugiej magistrali I2C, konfliktów kanałów i nieprawidłowych przypisań pinów.
- Improv Serial wyłącza się przy konflikcie z portem lub pinami skonfigurowanego czujnika UART, umożliwiając wykorzystanie tych pinów przez czujnik. Zachowano ochronę pinów zajętych przez aktywne logowanie szeregowe.

### Konfiguracja

- Zwiększono maksymalną liczbę grup sterowania z 32 do 64, również w konfiguracji ekspanderów.
- Rozszerzono eksport JSON ekspanderów o typ przycisku, jego funkcję i obsługę trybu konfiguracji. Import akceptuje tekstowe nazwy typów i funkcji oraz dotychczasowe wartości liczbowe.
- Dodano filtrowanie nieużywanych pinów na stronie ekspanderów; pola grup dla nieprzypisanych pinów pozostają puste i wyłączone.
- W domyślnej konfiguracji `platformio.ini` włączono `SUPLA_ROLLERSHUTTER`, `SUPLA_DS18B20` i polski język WWW (`UI_LANGUAGE=pl`); oznaczenie kompilacji to `NX26.10.23`. Obsługa BL0942 pozostaje domyślnie wyłączona.
- Domyślne współczynniki pomiarów BL0939 dostosowano do kalibracji NOUS B3T.

### Zmiany techniczne

- Przeniesiono teksty wielu stron interfejsu WWW do pamięci flash i dodano funkcje ich bezpośredniego wyświetlania, ograniczając zajęcie RAM przez teksty na ESP8266.
- Dodano własny komponent informacji o urządzeniu korzystający z mechanizmu tłumaczeń.

### Zmiany wymagające działania

- Dla innych urządzeń z BL0939 niż NOUS B3T należy sprawdzić pomiary po zmianie domyślnych współczynników. Własne wartości `SUPLA_BL0939_VOLTAGE_REFERENCE`, `SUPLA_BL0939_CURRENT_REFERENCE` i `SUPLA_BL0939_POWER_REFERENCE` nadal mają pierwszeństwo.
- MQTT z weryfikacją certyfikatu brokera na ESP8266 wymaga skonfigurowania certyfikatu CA. Włączenie MQTT na tej platformie wyłącza protokół SUPLA i odwrotnie.
- Dotychczasowa konfiguracja ekranów TFT pozostaje aktywna do edycji i zapisania stron w nowym edytorze. Zapis zastępuje wcześniejsze przypisania; nie są one automatycznie konwertowane.
- Po zapisie ustawień oznaczonych komunikatem o wymaganym restarcie należy użyć wspólnego przycisku restartu, aby zastosować zmiany.

Zakres opracowania: kod projektu i konfiguracja. Pominięto szczegóły zmian w bibliotekach zewnętrznych, w tym `lib/supla-device`, oraz dodane źródła bibliotek Adafruit. Nie wykonywano kompilacji ani testów na urządzeniu.
