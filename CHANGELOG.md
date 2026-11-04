# Lista zmian

## SPLAN26.10.27.2

<!-- codex-changelog: 59d48cf9b34aff284d510cec1543ced81d4ed706..0b3df75fff0cec27089b165164afc03414ce55e5 -->
<!-- Wydanie gałęzi suplan. Zakres od wydania SPLAN26.10.27.1 (59d48cf) do 0b3df75 plus lokalne podbicie BUILD_VERSION. Skompilowane GUI-Generic-NX-ESP32 i GUI-Generic-NX-ESP8266 (zestaw odchudzony) z SUPLA_SUPLAN; bez testów na urządzeniu. -->

### Nowe funkcje

- SupLAN: nowy tryb powiązania „Temperatura przez serwer → lokalny przekaźnik”. Temperatura jest odczytywana przez połączenie urządzenia z serwerem (Server Stream), a nie bezpośrednio w sieci lokalnej, więc źródłem może być urządzenie w innej lokalizacji albo kanał wirtualny. Progi włączenia i wyłączenia przekaźnika działają jak w zwykłym trybie temperatury, przekaźnik jest opcjonalny, a przy powiązaniu widać status dostępu i odczytaną temperaturę.

## SPLAN26.10.27.1

<!-- codex-changelog: 1fecd170f0600eef676f98c86a121bd819d76c04..6b4380297ce6c8ecb31618128cfd06d62fbb49a0 -->
<!-- Wydanie gałęzi suplan. Zakres od wydania SPLAN26.10.24.1 (1fecd17) do 6b43802 plus lokalne podbicie BUILD_VERSION. Zawiera scalenie main 3efc6a6 (zmiany do NX26.10.26.2 opisane w ich wpisach, tu tylko późniejsze 2d5ab77, 5cae9a2, 6b3ee33, 3efc6a6), aktualizację biblioteki supla-device z gałęzi suplan do cd5fad70 (c30725f) i obsługę zdalnych kanałów w termostacie (6b43802). Pominięto builder.yaml i kod biblioteki w lib/. Skompilowane GUI-Generic-NX-ESP32 z SUPLA_SUPLAN i GUI-Generic-NX-ESP8266; bez testów na urządzeniu. -->

### Nowe funkcje

- SupLAN: termostat może korzystać z kanałów innych urządzeń SupLAN wybranych w Cloud: termometru głównego i pomocniczego, czujnika wyłączającego, termostatu nadrzędnego, przełącznika pompy oraz źródła ciepła lub chłodu. Strona termostatu pokazuje takie przypisanie jako „Kanał zdalny #id - zachowaj przypisanie” i zapis strony go nie zmienia. Ekran termostatu (OLED, TFT) pokazuje temperaturę ze zdalnego termometru.
- SupLAN: biblioteka supla-device zaktualizowana do najnowszej wersji z gałęzi SupLAN (zdalne kanały w konfiguracji termostatu, uprawnienia oddzielone od dostępności kanału).
- Termopary MAX6675, MAX31855 i MAX31856 na SPI (`SUPLA_THERMOCOUPLE`), każda z własnym pinem CS i kanałem temperatury. Obsługiwane w imporcie i eksporcie szablonów Tasmota.
- BMP280: ustawienie wysokości n.p.m. do przeliczenia ciśnienia.

### Konfiguracja

- GPIO Parameters: opcjonalne sortowanie pinów według grupy urządzenia.
- GPIO Parameters: przy pinie przycisku jest odnośnik do jego ustawień w Button Parameters.

## SPLAN26.10.24.1

<!-- codex-changelog: f1a16abfb5a27a4cba26fd9f046deabba3b9b51a..ca4397842d21820c3bc86e3e890318b27181d436 -->
<!-- Wydanie gałęzi suplan. Zakres od scalenia NX26.10.23.5 (f1a16ab) do HEAD suplan (ca43978) plus lokalne podbicie BUILD_VERSION. Obejmuje nieopisaną wcześniej wersję SPLAN26.10.23.1 (biblioteka supla-device z gałęzi suplan, flaga SUPLA_SUPLAN, strona /suplan), zmianę TFT z main (5e7fa42) oraz PR #58 i #59. Pominięto builder.yaml i kod biblioteki w lib/; łatki w patches/ są częścią aktualizacji biblioteki. SupLAN sprawdzony na ESP32 i ESP8266 (wersja odchudzona) z serwerem suplan-cloud.supla.org; zmiany TFT nietestowane. -->

### Nowe funkcje

- SupLAN (`SUPLA_SUPLAN`, wersja testowa): bezpośrednia komunikacja urządzeń SUPLA w sieci lokalnej, bez serwera i internetu. Wymaga serwera testowego SupLAN (`suplan-cloud.supla.org`), protokołu 29 i połączenia TLS. Na ESP8266 brakuje pamięci przy wielu funkcjach; działa bez HVAC, rolet, ADC, MQTT, Improv i ekspanderów I/O.
- SupLAN: strona „SupLAN” w menu Integracje z powiązaniami do kanałów innych urządzeń (do 4 na ESP8266, do 8 na ESP32): zdalna temperatura włącza i wyłącza lokalny przekaźnik według progów, kliknięcie zdalnego przycisku przełącza lokalny przekaźnik, lokalny przekaźnik steruje zdalnym. Przy powiązaniu widać status dostępu i odczytaną temperaturę. Powiązania trafiają do kopii zapasowej konfiguracji.
- SupLAN: pod opisem strony jest przycisk „Restartuj teraz”.
- TFT ILI9341: nowy układ strony „Lista - 8 wierszy”, w którym na jednej stronie mieszają się pomiary, stany przekaźników i wejść binarnych, zegary i skrócony odczyt termostatu.

### Poprawki

- SupLAN: lokalny przekaźnik powiązany ze zdalnym co 3 s porównuje z nim stan i ponawia komendę przy różnicy. Komenda wysłana, gdy drugie urządzenie się restartowało, nie gubi się już do następnej zmiany. Zdalny przekaźnik przełączony inną drogą wraca do stanu lokalnego.
- TFT ILI9341: większe nazwy i lepsze dopasowanie kafelków w układzie 2x2. Przyciski termostatu zmieniają nastawę co 0,1 °C, a tryb jest opisany jako „Auto” albo „Ręczny”.

## NX26.11.04.1

<!-- codex-changelog: 9385c730de27efd20d3b51fa91a569f24f30c672..a147c94b09fe8f0b7d17aaa6f2c5c173bc0ba34b -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD na main oraz lokalne podbicie BUILD_VERSION do NX26.11.04.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania, zmiany dokumentacji jako osobne punkty oraz techniczne zmiany zestawu flag kompilacji. Wewnętrzne zmiany biblioteki supla-device pominięto zgodnie z procedurą. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano diodę statusową WS2812 na ESP32, dostępną jako funkcja GPIO (`SUPLA_WS2812_STATUS_LED`, włączona domyślnie na ESP32). Jeden piksel świeci na zielono z niską jasnością i korzysta ze standardowych sekwencji oraz ustawień diody statusowej SUPLA.

### Poprawki

- Pozycje przycisków, wejść binarnych i przekaźników ekspanderów w siatce OLED odpowiadają przypisanym numerom grup. Liczba stron uwzględnia również przerwy w numeracji grup (`SUPLA_OLED`, `SUPLA_IO_EXPANDER`).
- Ujednolicono przypinanie przycisków góra/dół rolet jako przycisków wewnętrznych biblioteki SUPLA (`SUPLA_ROLLERSHUTTER`). Usunięto osobne akcje naciśnięcia i zwolnienia dla ustawienia ruchu podczas trzymania przycisku.

## NX26.11.02.2

<!-- codex-changelog: 2f7d94988c60943e098708c2b6c28b351e0fc1f8..9385c730de27efd20d3b51fa91a569f24f30c672 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.11.02.2. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania, builder.yaml, zmiany dokumentacji jako osobne punkty oraz lokalne włączenie SUPLA_OUTPUT_PROTECTION i SUPLA_OUTPUT_CONDITIONS. Opis oparto na różnicach kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano obliczanie punktu rosy i indeksu cieplnego na podstawie istniejących kanałów temperatury i wilgotności (`SUPLA_CALCULATED_SENSORS`). Można skonfigurować do ośmiu zestawów, z osobnym wyborem obu obliczeń. Wyniki otrzymują własne kanały temperatury SUPLA, dostępne również jako źródła na TFT; niedostępność źródła oznacza niedostępny wynik. Konfiguracja jest uwzględniana w kopii zapasowej.
- Dodano opcję obrotu dotyku TFT o 180° dla paneli z odwróconymi obiema osiami (`SUPLA_TFT_ILI9341`, ESP32). Domyślne mapowanie pozostaje bez zmian, a diagnostyka pokazuje kalibrację używaną przez urządzenie.

### Poprawki

- Naprawiono przełączanie przekaźników wirtualnych przez dotknięcie kafelka TFT (`SUPLA_TFT_ILI9341`, `SUPLA_VIRTUAL_RELAY`, ESP32). Zachowano anulowanie kliknięcia przy przesunięciu palca.

## NX26.11.02.1

<!-- codex-changelog: 4e60d4eede6b9616da55e2c8beb8c56d287725f3..2f7d94988c60943e098708c2b6c28b351e0fc1f8 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.11.02.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicy kodu; bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Na siatce kanałów OLED etykiety przycisków i wejść binarnych ekspanderów uwzględniają przypisany numer grupy, tak jak etykiety przekaźników (`SUPLA_IO_EXPANDER`).

## NX26.11.01.1

<!-- codex-changelog: d0d987356fdba39888542b9663772f476154eb91..4e60d4eede6b9616da55e2c8beb8c56d287725f3 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.11.01.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania i zmiany dokumentacji jako osobne punkty. Opis oparto na różnicach kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano wybór działania fizycznych przycisków rolet: ruch automatyczny po naciśnięciu albo ruch podczas trzymania z zatrzymaniem po puszczeniu przycisku monostabilnego (`SUPLA_ROLLERSHUTTER`). Ustawienie jest dostępne osobno dla każdej rolety i obsługuje przyciski lokalne oraz ekspanderów.

### Poprawki

- Wejścia binarne ekspanderów z przypisaną grupą otrzymują numer kanału SUPLA według reguły „grupa − 1”, analogicznie do przekaźników. Ta sama reguła obowiązuje przy imporcie JSON; zachowano kontrolę kolizji kanałów.
- Dodano domyślne nazwy wejść binarnych ekspanderów w formacie `IN_01`, wyznaczane z numeru kanału SUPLA.
- Poprawiono współdzielenie kanału przez oba kierunki silnika rolety oraz zmianę grupy silnika, także przy odwróconej polaryzacji GPIO.
- Dodano bezpośredni wybór funkcji przycisku rolety góra/dół w konfiguracji GPIO i ekspanderów oraz ujednolicono nazwy funkcji silnika i przycisków.
- Uporządkowano parametry I/O według grup, z jednym przyciskiem zapisu. Odnośniki z GPIO otwierają parametry właściwej grupy; dodano powrót do funkcji GPIO i poprawiono układ konfiguracji GPIO na telefonach.

### Konfiguracja

- Usunięto formularz kalibracji ADE7953 i odczyt zapisanych współczynników `adeCal`. Przeliczanie pomiarów korzysta ze współczynników ustalonych podczas kompilacji przez `SUPLA_ADE7953_*_REFERENCE` (`SUPLA_ADE7953`).

## NX26.10.31.1

<!-- codex-changelog: d9a5a52709be23fdba16737a9ba3736c7ed3a78a..d0d987356fdba39888542b9663772f476154eb91 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.10.31.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto wcześniej opisane przygotowanie wydania NX26.10.30.2; zmiany dokumentacji nie stanowią osobnych punktów. Opis oparto na różnicach kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano wygładzoną ikonę zębatki po lewej stronie górnego paska TFT, wskazującą wejście do menu przy aktywnym dotyku (`SUPLA_TFT_ILI9341`, ESP32).
- Dodano pozycję „Sieć” w menu TFT z aktualnym adresem IPv4, typem połączenia Wi-Fi/LAN i stanem połączenia z SUPLA. Dane są odświeżane podczas wyświetlania.

### Poprawki

- Uzupełniono jednostki °C i % na kafelkach temperatury i wilgotności oraz °C przy temperaturze bieżącej i zadanej na małym kafelku termostatu. Dobór czcionki uwzględnia miejsce na jednostki.
- Poprawiono wyświetlanie ciśnienia BME280 i innych czujników z kanałem wtórnym na skonfigurowanych stronach TFT oraz numer kanału prezentowany na liście źródeł.
- W podsumowaniu liczników trójfazowych TFT moc, napięcie i prąd są pokazywane osobno dla L1, L2 i L3, a energia kWh jako suma faz. Ujednolicono rozmiar cyfr w podsumowaniach i dopasowanie długich wartości do komórek tabeli.
- Wygładzono łuk małego termostatu i usunięto jego podziałkę. Dolny pasek pełnego widoku termostatu zawiera dwa przyciski: zasilanie i Auto/Ręczny; usunięto z niego zduplikowaną zębatkę menu.
- Ograniczono przypadkowe przełączenia przekaźników podczas przewijania TFT: ruch palca większy niż 8 pikseli anuluje kliknięcie. Poprawiono dopasowanie kółka przełącznika OFF na kafelkach 2×2.
- Rozszerzono rejestrację rosnąco według numeru kanału SUPLA na rolety, wyjścia PWM PCA9685, przyciski i wejścia binarne ekspanderów.
- Zmieniono format domyślnych nazw wyjść przekaźnikowych ekspanderów z `OUT01` na `OUT_01`.

## NX26.10.30.2

<!-- codex-changelog: 9b11f158497ef3df076b3625566d1b7b56b943d3..d9a5a52709be23fdba16737a9ba3736c7ed3a78a -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.10.30.2. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto zmiany .agents, platformio.ini dotyczące poprzedniego wydania oraz wcześniejszy wpis CHANGELOG.md. Opis oparto na różnicach kodu; bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Przekaźniki ekspanderów są rejestrowane rosnąco według numeru kanału SUPLA, niezależnie od kolejności zapisanych rekordów pinów.

## NX26.10.30.1

<!-- codex-changelog: f4b48a24fe803e6c5ff7d179c48d4bbc370e220c..9b11f158497ef3df076b3625566d1b7b56b943d3 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.10.30.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto zmiany builder.yaml, UserManual.md oraz wcześniejsze wpisy CHANGELOG.md. Opis oparto na różnicach kodu; kompilacja ESP32-C3 nie rozpoczęła się z powodu niezgodnej wersji PlatformIO Core, bez testów na urządzeniu. -->

### Nowe funkcje

- Dodano obsługę dwukanałowego licznika ADE7953 w Shelly 2PM Gen3 (`SUPLA_ADE7953`) przez I2C. Oba tory raportują wspólne napięcie oraz osobny prąd, moc czynną i trwałą energię czynną, z obsługą błędów komunikacji, ponownej inicjalizacji i kalibracji.
- Dodano szablon Shelly 2PM Gen3 oraz symetryczny import i eksport funkcji ADE7953 IRQ i RST w szablonach Tasmota.

### Poprawki

- Poprawiono inicjalizację wyjść MCP23017 przez ustawienie zapisanego stanu przed przełączeniem pinu w tryb wyjściowy.

## NX26.10.29.3

<!-- codex-changelog: a14f77488415f8c87915c322016adc59972dc230..f4b48a24fe803e6c5ff7d179c48d4bbc370e220c -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.10.29.3. Uwzględniono wynik końcowy kodu, w tym wycofanie wieloinstancyjnej obsługi I2C. Lokalna zmiana wersji nie jest zawarta w hashu końcowym. Pominięto zmiany .agents, builder.yaml oraz wcześniejsze wpisy CHANGELOG.md. Opis oparto na różnicach kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano dla ESP32 układ partycji 4 MB bez OTA oraz układ 8 MB z OTA, oba z aplikacją do 3,75 MB i SPIFFS 128 KB.

### Poprawki

- Przywrócono pojedynczą skonfigurowaną instancję każdego typu czujnika I2C oraz wcześniejsze wykrywanie pierwszego pasującego urządzenia.
- Poprawiono działanie globalnego i lokalnego sortowania pinów ekspanderów według grupy urządzenia.
- Usunięto zduplikowane mapowania PWM w imporcie szablonów dla konfiguracji RGBW.

## NX26.10.29.1

<!-- codex-changelog: 6edb8e0daba5e66f5de86351559c1067c173baa1..a14f77488415f8c87915c322016adc59972dc230 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne przygotowanie BUILD_VERSION NX26.10.29.1 i tego wpisu. Lokalne zmiany wydania nie są zawarte w hashu końcowym. Pominięto zmiany .agents, builder.yaml oraz wcześniejsze wpisy CHANGELOG.md. Opis oparto na różnicach kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano import i eksport funkcji przycisków w szablonach JSON, w tym obsługę przycisków 5–8.
- Dodano obsługę wielu instancji BME280, BMP280, SHT3x i LM75 na dostępnych adresach obu magistral I2C. Każda instancja zachowuje własne kanały SUPLA, a wykryta magistrala i adres są prezentowane w konfiguracji oraz diagnostyce.

### Poprawki

- Poprawiono import konfiguracji ekspanderów: kanały przekaźników grupowanych odpowiadają numerowi grupy, istniejące kanały mogą zostać bezpiecznie zastąpione, a konflikty kanałów są odrzucane.
- Zaktualizowano przykładowe konfiguracje boneIO pod kątem przypisań kanałów i grup ekspanderów.

## NX26.10.27.1

<!-- codex-changelog: edf03903baefba56083ecc87ce88ec008ac98594..6edb8e0daba5e66f5de86351559c1067c173baa1 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne zmiany SHT4x, importu/eksportu I2C_SENSORS, dokumentacji i BUILD_VERSION NX26.10.27.1. Lokalne zmiany nie są zawarte w hashu końcowym. Pominięto zmiany skilla i builder.yaml oraz wcześniej opisane przygotowanie NX26.10.26.2. Opis oparto na różnicach kodu i lokalnym sterowniku SHT4x; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano obsługę termopar przez MAX6675, MAX31855 i MAX31856 (`SUPLA_THERMOCOUPLE`) z przypisaniem pinów SPI i CS w GPIO Functions oraz importem i eksportem szablonów. MAX6675 i MAX31856 korzystają z termopar typu K. Flaga jest włączona w domyślnej konfiguracji kompilacji.
- Dodano czujniki temperatury LM75, LM75B i LM75C (`SUPLA_LM75`) z rozdzielczością 0,5°C i automatycznym wykrywaniem adresu 0x48–0x4F na skonfigurowanych magistralach I2C. Wykrywanie ACK nie potwierdza modelu.
- Dodano SHT40, SHT41 i SHT45 (`SUPLA_SHT4X`) jako jeden kanał temperatury i wilgotności SUPLA. Wykrywanie sprawdza adresy 0x44 i 0x45 na skonfigurowanych magistralach I2C; ACK nie potwierdza modelu. Pomiary nie blokują oczekiwania na konwersję, sprawdzają CRC obu wartości i ponawiają odczyt po błędzie na tej samej magistrali i pod tym samym adresem.
- Rozszerzono szablony JSON projektu o `I2C_SENSORS`: import i eksport typu, włączenia i kanałów dla LM75, VL53L0X, BMP180, BMP280, BME280, SHT3x, SHT4x, AHT10, BH1750, INA219 oraz OLED. Obsługiwanych jest wiele rekordów, w tym kanały ciśnienia; import sprawdza dostępność flag, duplikaty, limity i konflikty kanałów. Rozszerzenie nie jest łączone z `EXPANDERS`.

### Konfiguracja

- Dodano ustawienie wysokości n.p.m. dla BMP280 (`SUPLA_BMP280`) w zakresie od −500 do 9000 m, przekazywane do sterownika czujnika.
- Dodano opcjonalne sortowanie GPIO według numeru grupy urządzenia.
- Dodano odnośniki z GPIO Functions do ustawień konkretnego przycisku, również przycisków drabinki rezystorowej.

## NX26.10.26.2

<!-- codex-changelog: b02e2b1204f3f9b22cbfc4998826f4a94041fdf6..edf03903baefba56083ecc87ce88ec008ac98594 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD. Lokalne przygotowanie wydania obejmuje wyłącznie BUILD_VERSION NX26.10.26.2 i ten wpis; zmiany te nie są zawarte w hashu końcowym. Pominięto zmiany builder.yaml i wcześniej opisane przygotowanie NX26.10.26.1. Opis zweryfikowano na podstawie różnic kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano obsługę czujników temperatury i wilgotności SHT30, SHT31 i SHT35 (`SUPLA_SHT3X`) jako jednego kanału SUPLA. Automatyczne wykrywanie sprawdza adresy `0x44` i `0x45` najpierw na I2C 1, następnie na I2C 2 przy włączonym `SUPLA_SECOND_I2C`; odpowiedź statusu jest weryfikowana przez CRC. Temperatura i wilgotność są dostępne również na stronie głównej.
- Odczyty SHT3x sprawdzają CRC obu pomiarów. Po czterech kolejnych błędach kanał zgłasza niedostępność, a sterownik ponawia inicjalizację na tej samej magistrali i pod tym samym adresem.

## NX26.10.26.1

<!-- codex-changelog: 0c9015363700d1337b5d3ef9bc96ea1ae5fc92c5..b02e2b1204f3f9b22cbfc4998826f4a94041fdf6 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD. Lokalne przygotowanie wydania obejmuje wyłącznie BUILD_VERSION NX26.10.26.1 i ten wpis; zmiany te nie są zawarte w hashu końcowym. Pominięto zmiany AGENTS.md, builder.yaml i wcześniej opisane przygotowanie NX26.10.25.1. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano automatyczne wykrywanie magistrali i obsługiwanych adresów czujników I2C oraz OLED. Wykrywanie sprawdza najpierw I2C 1, następnie I2C 2 przy włączonym `SUPLA_SECOND_I2C`. BME280, BMP280 i BMP180 są rozpoznawane dodatkowo przez identyfikator układu.
- Sonoff Dual R3 (`SUPLA_CSE7761`): dodano osobną funkcję GPIO „CSE7761 RX - Sonoff Dual R3”, która wykorzystuje wartość bezwzględną mocy obu wejść do odczytów i naliczania energii pobranej. Zwykły tryb CSE7761 zachowuje znak mocy. Nowy wariant jest obsługiwany w eksporcie i imporcie szablonów.

### Poprawki

- Ekspandery: formularz przesyła zmienione ustawienia pinów i ostrzega przed przekroczeniem limitu liczby parametrów. Przydział kanałów wyjściowych odbywa się po odczytaniu ustawień funkcji i grup.
- Ekspandery: wprowadzono wspólne pule numerów dla wyjść i wejść oraz zapisywanie historii przydzielonych numerów, uwzględnianej również w eksporcie i imporcie szablonów. Zmiana funkcji w obrębie kategorii wyjść albo wejść zachowuje numer kanału.
- Poprawiono walidację powtarzających się ról przycisków panelu wyświetlacza w konfiguracji ekspanderów.
- Sterowniki czujników I2C korzystają z wybranej magistrali, również przy ponownej inicjalizacji. OLED obsługuje wykryty adres 0x3C lub 0x3D, a BH1750 adres 0x23 lub 0x5C.
- Strona czujników I2C i diagnostyka pokazują wykrytą magistralę oraz adres urządzenia. Odczyty kanałów przy skonfigurowanych ekspanderach są uporządkowane według kategorii i numerów; ograniczono liczbę przeszukiwań listy kanałów podczas generowania strony.

### Konfiguracja

- Ekspandery: dodano wspólne filtry używanych i nieużywanych pinów oraz sortowanie rosnąco według grupy urządzenia. Oznaczenia pinów zawierają numer ekspandera.
- Zastąpiono ręczny wybór magistrali OLED automatycznym wykrywaniem. W domyślnej konfiguracji kompilacji włączono `SUPLA_OLED`.
- Przy skonfigurowanych ekspanderach nowe przydziały magistrali DS18B20 preferują zakres 64–73, a pozostałych czujników 74–127; przy braku miejsca wykorzystywane są dostępne zakresy zastępcze.

## NX26.10.25.1

<!-- codex-changelog: 3df55676e264c15309071670c3a78442d3cdd572..0c9015363700d1337b5d3ef9bc96ea1ae5fc92c5 -->
<!-- Zakres Git od ostatniego opisanego wydania do HEAD na gałęzi main. Włoski i czeski interfejs, włączone w tym zakresie przez scaloną gałąź, opisano już w NX26.10.23.5 i nie powtórzono. Lokalne przygotowanie wydania: BUILD_VERSION NX26.10.25.1 oraz korekta instrukcji obsługi kafelka przekaźnika; zmiany lokalne nie są zawarte w hashu końcowym. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- TFT ILI9341 na ESP32 (`SUPLA_TFT_ILI9341`): dodano obsługę dotyku XPT2046. Gesty zmieniają strony, a dotknięcie kafelka termostatu otwiera sterowanie. Dotknięcie kafelka przekaźnika przełącza jego stan.
- Dodano układ listy z 8 wierszami, który może łączyć pomiary, stany przekaźników i czujników binarnych, zegar oraz termostat.

### Poprawki

- Ulepszono rozpoznawanie dotyku, gestów i przytrzymania przycisków temperatury. Ustawienie termostatu można zmieniać co 0,1°C, a przytrzymanie −/+ powtarza zmianę.
- Dodano diagnostykę dotyku z odczytem surowych i ekranowych współrzędnych oraz ostatniego zdarzenia i akcji. Poprawiono obsługę potwierdzenia wyłączenia termostatu i nawigację dotykową po menu.

### Konfiguracja

- Piny SPI MISO, Touch CS i opcjonalny Touch IRQ można przypisać w GPIO Parameters. Konfiguracja dotyku i gestów jest dostępna w ustawieniach TFT; funkcja działa pod istniejącą flagą `SUPLA_TFT_ILI9341`.

## NX26.10.23.5

<!-- codex-changelog: c0ecc582b7dc6e3dbb3df88e4eeefa1ecaea3e45..3df55676e264c15309071670c3a78442d3cdd572 -->
<!-- Szkic obejmuje powyższy zakres Git (wyłącznie podbicie wersji i wpis changeloga NX26.10.23.4) oraz lokalne zmiany: nowe słowniki src/src/language/it.h i cs.h, komentarz w src/src/language/language.h i BUILD_VERSION. Lokalne zmiany nie są zawarte w końcowym hashu. Kompilacje: GUI-Generic-NX-ESP8266 z UI_LANGUAGE=it i cs, GUI-Generic-NX-ESP32 z UI_LANGUAGE=cs (przed scaleniem NX26.10.23.4); bez testów na urządzeniu. -->

### Nowe funkcje

- Dodano włoski i czeski język interfejsu WWW (`UI_LANGUAGE=it`, `UI_LANGUAGE=cs`), obejmujący także teksty menu i ustawień wyświetlaczy OLED i TFT. Brakujące tłumaczenia korzystają z tekstów angielskich.

## NX26.10.23.4

<!-- codex-changelog: 0a271a094d6bc5c868a4d29029c8ca171c1140b6..c0ecc582b7dc6e3dbb3df88e4eeefa1ecaea3e45 -->

<!-- Szkic na podstawie różnic kodu w powyższym zakresie oraz lokalnego podbicia BUILD_VERSION do NX26.10.23.4, którego końcowy hash jeszcze nie zawiera. Nie powtórzono zmian tłumaczeń TFT i komunikatów OLED/TFT opisanych już w NX26.10.23.3. Pominięto zmiany .codex/, .github/, builder.yaml, builder.schema.json oraz redakcję wcześniejszego wpisu changeloga. Nie wykonywano kompilacji ani testów na urządzeniu. -->

### Poprawki

- TFT ILI9341 na ESP32 (`SUPLA_TFT_ILI9341`, termostat z `SUPLA_HVAC`): odświeżono widok termostatu w układzie jednego i dwóch kafelków. Nastawa jest wyświetlana wewnątrz łuku, a aktualna temperatura obok ikony termometru. Poprawiono polskie znaki w opisie trybu i niezależne odświeżanie oznaczeń obu kafelków.
- TFT: wygładzono łuk, znaczniki temperatury i ikony menu termostatu. Kolor łuku rozróżnia tryb ręczny, program i chłodzenie.
- TFT: poprawiono wygląd termometru, kropli wilgotności, manometru, linijki, błyskawicy i zegara. W układzie dwóch kafelków powiększono symbole pomiarów, przekaźnika i wejścia binarnego, dopasowując je do orientacji ekranu.
- TFT: przywrócono krótkie oznaczenia `ON/OFF` dla przekaźników i czujników binarnych. Stan aktywny jest zielony, nieaktywny jasnoszary; przekaźnik ma ikonę przełącznika, a wejście binarne otwartego lub zamkniętego styku.

### Konfiguracja

- TFT z `SUPLA_HVAC`: dodano opcję „Termostat pokojowy – Menu”, domyślnie ukrytą. Włącza dolny pasek ikon w widoku jednego kafelka termostatu i działa po zapisaniu bez restartu. Pasek prezentuje funkcje i stan pracy; sterowanie korzysta z istniejących przycisków sprzętowych.

## NX26.10.23.3

<!-- codex-changelog: d8435751662acfd54c5dc306bc650c38bccd70b9..0a271a094d6bc5c868a4d29029c8ca171c1140b6 -->

<!-- Szkic obejmuje powyższy zakres Git oraz lokalne zmiany src/src/display/oled.cpp, src/src/display/tft_ili9341.cpp, słowników src/src/language/{en,pl,de,fr,es}.h i BUILD_VERSION. Lokalne poprawki nie są zawarte w końcowym hashu. Pominięto procedurę wydania i wcześniejszy wpis changeloga. Nie wykonywano kompilacji ani testów na urządzeniu. -->

### Poprawki

- TFT ILI9341 (`SUPLA_TFT_ILI9341`): podłączono etykiety edytora stron, źródeł danych i menu wyświetlacza do wybranego języka interfejsu. Skrócono opisy i wykorzystano wspólne etykiety tłumaczeń.
- TFT: usunięto nieaktualną wskazówkę o konieczności restartu po zmianie orientacji oraz zbędny komunikat o zapisywaniu ustawień.
- OLED i TFT: ujednolicono komunikat błędu zapisu za pomocą wspólnego klucza tłumaczenia.

## NX26.10.23.2

<!-- codex-changelog: ca782670634a2cdfce5bcc45d1ac74ad951b0be9..d8435751662acfd54c5dc306bc650c38bccd70b9 -->

<!-- Szkic na podstawie różnic kodu po ostatnim opisanym wydaniu, z lokalnym podbiciem BUILD_VERSION do NX26.10.23.2. Pominięto zmiany procedury generowania changeloga i redakcję wcześniejszego wpisu. Nie wykonywano kompilacji ani testów na urządzeniu. -->

### Poprawki

- BMP280 (`SUPLA_BMP280`): dodano wykrywanie czujnika pod adresem I2C `0x77`, gdy inicjalizacja pod `0x76` się nie powiedzie. Etykieta w konfiguracji wskazuje oba obsługiwane adresy.
- W środowiskach ESP32C3, ESP32C5, ESP32S2, ESP32S3 i ESP32-SINGLE-CORE dodano `lib_ignore = Zigbee`, aby zapobiec błędom linkowania powodowanym przez automatyczne dołączanie biblioteki Zigbee z rdzenia Arduino. Środowiska ESP32C6 z Zigbee pozostają bez zmian.

## NX26.10.23.1

<!-- codex-changelog: 078055f749afb05adc54904088ed0b90cfb8f779..ca782670634a2cdfce5bcc45d1ac74ad951b0be9 -->

<!--
Zmiany od tagu `ci-sources-NEW26.10.20.2` do commita `f1eaabab`.
Opis przygotowany na podstawie różnic w kodzie, obejmujący zmiany zapisane w commicie `f1eaabab`.
-->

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

<!--
Zakres opracowania: kod projektu i konfiguracja. Pominięto szczegóły zmian w bibliotekach zewnętrznych, w tym `lib/supla-device`, oraz dodane źródła bibliotek Adafruit. Nie wykonywano kompilacji ani testów na urządzeniu.
-->
