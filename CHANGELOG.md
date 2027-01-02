# Lista zmian

## NX27.01.02.2

<!-- codex-changelog: 700005d01425eb4a3347f811884059367e443365..db0159e0132c7cfdc361a2c98d62e9a4d92341f4 -->
<!-- Statystyki oświetlenia opisano w NX27.01.02.1. Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION, kafelek sumy mocy, sumowanie 64-bitowe i instrukcję. Sprawdzono kod oraz model zapisu i sumowania bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Kafelek **Moc (L1 + L2 + L3)** na TFT (`SUPLA_TFT_ILI9341`) pokazuje sumę mocy czynnej trzech faz w watach, także dla liczników z linku bezpośredniego.

## NX27.01.02.1

<!-- codex-changelog: dfad062bc538eff478d5053792402eb551ee55e6..700005d01425eb4a3347f811884059367e443365 -->
<!-- Poprawkę HVAC opisano w NX27.01.01.1. Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION, statystyki oświetlenia, ochronę liczników przy odtwarzaniu kopii i instrukcję. Sprawdzono kod i model zapisu bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- SUPLA pokazuje czas pracy i żywotność źródła światła dla fizycznych przekaźników (`SUPLA_RELAY`) ustawionych jako włącznik światła lub automat schodowy.

## NX27.01.01.1

<!-- codex-changelog: e1b84b3eb6a83029a9d2d31939f9f0fe033d3940..dfad062bc538eff478d5053792402eb551ee55e6 -->
<!-- Zmianę ADE7953 opisano w NX26.12.31.7. Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION, poprawkę HVAC i kontrolę zgodności zapisu przy aktualizacji SuplaDeviceESP32. Sprawdzono kod i skrypt aktualizacji bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32 termostat HVAC po restarcie zachowuje zapisane bezwzględne limity temperatury pomieszczenia i czujnika pomocniczego.

## NX26.12.31.7

<!-- codex-changelog: 78cec0af071889b35f3789af7e01f4cc7c69690d..e1b84b3eb6a83029a9d2d31939f9f0fe033d3940 -->
<!-- Poprawkę TLS opisano w NX26.12.31.6. Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION i obsługę flag braku obciążenia w ADE7953.cpp. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Poprawki

- Gdy ADE7953 w Shelly 2PM wykryje brak obciążenia na jednym z wyjść, firmware pokazuje dla niego 0 W i nie nalicza energii.

### Nowe funkcje

- Do przykładów Lua dodano grę [Snake](examples/lua/s-tft-snake.lua) na ekran TFT ze sterowaniem gestami lub przyciskami ekranowymi.

## NX26.12.31.6

<!-- codex-changelog: e4f0eae41ccac6090393ddb244d1f9115eb0bba8..78cec0af071889b35f3789af7e01f4cc7c69690d -->
<!-- Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION i pominięcie flagi BEARSSL_SSL_BASIC podczas wczytywania ESP_SSLClient.h na ESP32. Weryfikacja statyczna bez kompilacji. -->

### Poprawki

- Poprawiono obsługę ESP_SSLClient w builderze dla ESP32, gdy kompilacja kończyła się błędem `esp_ssl_debug_print`.

## NX26.12.31.5

<!-- codex-changelog: 9d2e35085018b4871b1b7cea822be181b420a296..e4f0eae41ccac6090393ddb244d1f9115eb0bba8 -->
<!-- Poprawkę nagłówków TLS opisano w NX26.12.31.4. W builder.yaml usunięto oznaczenie testowe SUPLA_ESP_SSLCLIENT. Lokalnie zmieniono BUILD_VERSION. Weryfikacja statyczna bez kompilacji. -->

### Zmiany techniczne

- Działanie firmware pozostaje bez zmian względem NX26.12.31.4.

## NX26.12.31.4

<!-- codex-changelog: deba88ecfb507b18e296873b90c75bdcbff020fa..9d2e35085018b4871b1b7cea822be181b420a296 -->
<!-- Zmiany Lua opisano w NX26.12.31.3. Poza zakresem commitów uwzględniono lokalne zmiany w lua_http.cpp, supla_ssl_client.cpp i BUILD_VERSION. Weryfikacja statyczna bez kompilacji. -->

### Poprawki

- Poprawiono wykrywanie biblioteki ESP_SSLClient w builderze dla ESP32, gdy generowanie firmware kończyło się błędem braku pliku `bssl/bearssl_x509.h`.

## NX26.12.31.3

<!-- codex-changelog: 2f1273d7b2df6132bb9806a64dcdb5a07c41b696..deba88ecfb507b18e296873b90c75bdcbff020fa -->
<!-- Kalibrację ADE7953 opisano w NX26.12.31.2. Uwzględniono lokalne zmiany Lua, przykłady Q i R, instrukcję i BUILD_VERSION. W builder.yaml domyślnie zaznaczono SUPLA_ESP_SSLCLIENT dla ESP32. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Skrypty Lua na ESP32 mogą odczytać, czy termostat grzeje i czy przycisk jest wciśnięty, oraz reagować na kliknięcie, dwuklik i przytrzymanie.
- Przykłady Q i R pokazują sterowanie pompą CO z dwóch termostatów i obsługę dwóch przycisków.

## NX26.12.31.2

<!-- codex-changelog: 2959731001579f5eb3d4e9f2cf6b3569f203725b..2f1273d7b2df6132bb9806a64dcdb5a07c41b696 -->
<!-- Zmianę Lua opisano w NX26.12.31.1. Poza zakresem commitów uwzględniono lokalną korektę ADE7953, aktualizację UserManual.md i BUILD_VERSION. Weryfikacja obliczeń bez kompilacji i testów sprzętowych. -->

### Poprawki

- W Shelly Plus 2PM, 2PM Gen3 i Gen4 skorygowano pomiary napięcia, prądu i mocy na obu wyjściach oraz naliczanie energii bez zmiany zapisanych stanów liczników.

## NX26.12.31.1

<!-- codex-changelog: 94739f7f7d8e0b67d4a65e306cb606c33dabb3b5..2959731001579f5eb3d4e9f2cf6b3569f203725b -->
<!-- Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION i rozszerzenie pierwszeństwa rejestracji SUPLA na wszystkie ESP32 w lua_device.cpp. Diagnostykę HTTPS z c1ffdd45 opisano w NX26.12.30.2. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na wszystkich ESP32 skrypty Lua większe niż 4 KiB czekają do 5 sekund na rejestrację w SUPLA, a w trybie offline startują bez tego oczekiwania.
- Przykład M pokazuje wynik pobierania prognozy z Open-Meteo i po błędzie ponawia próbę po minucie.

### Zmiany techniczne

- Na ESP32 domyślnie włączona flaga `SUPLA_ESP_SSLCLIENT` pozwala testować wspólną obsługę TLS dla połączeń z SUPLA i żądań HTTPS.

## NX26.12.30.2

<!-- codex-changelog: 0a542c6bcc11807a03dd8e8dc0c1588f4e450b49..94739f7f7d8e0b67d4a65e306cb606c33dabb3b5 -->
<!-- Obsługę NTC 10K opisano w NX26.12.30.1. Uwzględniono lokalną zmianę BUILD_VERSION, diagnostykę nx.http i przykład O. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32 z `SUPLA_LUA` wynik skryptu pokazuje przyczynę błędu HTTPS, gdy `nx.http` zwraca kod 0.

## NX26.12.30.1

<!-- codex-changelog: 58b0cacc82f038051ccffea5bc280a81dee299b9..0a542c6bcc11807a03dd8e8dc0c1588f4e450b49 -->
<!-- Commit 0a542c6b opisano w NX26.12.29.1. Poza zakresem commitów uwzględniono lokalną obsługę NTC 10K, szablony Shelly i zmianę BUILD_VERSION. Pominięto niezwiązane zmiany lokalne. Weryfikacja statyczna i symulacja przeliczeń bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Termistor NTC 10K (`SUPLA_NTC10K`) udostępnia temperaturę w °C na osobnym kanale SUPLA z wejścia A0 na ESP8266 lub ADC1 na ESP32.
- Szablony Tasmota obsługują import i eksport przypisań termistorów NTC 10K w grupach 1–8.
- Dodano szablony Shelly Plus 2PM (PCB v0.1.9) i Shelly 2PM Gen4, a istniejący szablon Shelly 2PM Gen3 obsługuje teraz pomiar temperatury wewnętrznej.

## NX26.12.29.1

<!-- codex-changelog: 7c6aa00574caea67246445280e53df222ae8ad6c..58b0cacc82f038051ccffea5bc280a81dee299b9 -->
<!-- Poza zakresem commitów uwzględniono lokalną zmianę BUILD_VERSION, patch bufora HTML dla ESP32 i jego obsługę w skryptach. Pominięto wpis poprzedniego wydania, zmiany etykiet w builder.yaml i niezwiązane zmiany lokalne. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32 przywrócono buforowanie HTML, aby przyspieszyć ładowanie stron konfiguracyjnych.

## NX26.12.28.2

<!-- codex-changelog: be44436e89a9b22dae65d73291262c3efcd2fc2e..7c6aa00574caea67246445280e53df222ae8ad6c -->
<!-- Opis na podstawie różnic w kodzie i konfiguracji oraz lokalnej zmiany BUILD_VERSION. Strony Lua na TFT i przykłady opisano w NX26.12.28.1. Pominięto zmiany redakcyjne, instrukcje dla agentów i lokalny wybór flag w platformio.ini. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Testowa funkcja SupLAN (`SUPLA_SUPLAN`, tylko ESP32) pozwala skonfigurować do 8 powiązań ze zdalnymi kanałami w panelu **Integracje → SupLAN**.
- Temperatura odczytana przez sieć lokalną lub serwer SUPLA może sterować lokalnym przekaźnikiem według osobnych progów włączenia i wyłączenia.
- Kliknięcie przycisku na innym urządzeniu może przełączać lokalny przekaźnik.
- Lokalny przekaźnik może sterować zdalnym, a SupLAN co 3 sekundy sprawdza zgodność ich stanów.
- Przy edycji ustawień termostatu w panelu WWW można zachować zdalne kanały przypisane w SUPLA Cloud.
- Ekrany termostatu na OLED i TFT pokazują odczyty ze zdalnego termometru głównego i pomocniczego.
- Kopia zapasowa obejmuje także powiązania SupLAN.

### Zmiany techniczne

- ESP32 korzysta z biblioteki SuplaDevice 26.12, a ESP8266 pozostaje przy wersji 26.8.

## NX26.12.28.1

<!-- codex-changelog: 7d78661d3d7de210e98b788c6d43c9a7f598ca04..be44436e89a9b22dae65d73291262c3efcd2fc2e -->
<!-- Commit be44436e opisano w NX26.12.27.2. Uwzględniono lokalną integrację Lua z TFT, przykłady, instrukcję i zmianę BUILD_VERSION. W opisie pominięto korekty nagłówków SPDX. Pozostałe lokalne zmiany w platformio.ini wyłączono z wydania. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Na ESP32 skrypt Lua może dodać do czterech własnych stron za dotychczasowymi ekranami TFT (`SUPLA_LUA` i `SUPLA_TFT_ILI9341`).
- Skrypt może wyświetlać łącznie do czterech kafelków z własnymi opisami, ikonami i kolorami oraz reagować na ich dotknięcie.
- Na osobnej stronie skrypt może pokazać bieżącą pogodę i prognozę na cztery dni.
- Po zatrzymaniu skryptu jego strony znikają, a układy zapisane w panelu WWW pozostają bez zmian.
- [Katalog przykładów Lua](https://github.com/krycha88/GUI-Generic-NX/tree/main/examples/lua) zawiera siedem nowych skryptów TFT.
  - [Salon](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/h-tft-salon.lua) pokazuje, jak dotknięciem zmienić kolor odczytu.
  - [Kotłownia](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/i-tft-kotlownia.lua) symuluje przełączanie pompy.
  - [Energia](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/j-tft-energia.lua) symuluje pobór energii z sieci i oddawanie nadwyżek.
  - [Temperatura](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/k-tft-temperatura.lua) wyświetla pomiar z czujnika SUPLA i zmienia kolor odczytu powyżej 25 °C.
  - [Pogoda offline](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/l-tft-pogoda-offline.lua) pokazuje przykładową prognozę na cztery dni.
  - [Pogoda z Open-Meteo](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/m-tft-open-meteo.lua) pobiera prognozę dla wybranych współrzędnych.
  - [Dom](https://github.com/krycha88/GUI-Generic-NX/blob/main/examples/lua/n-tft-dom.lua) pokazuje, jak ustawić progi temperatury i symulować włączanie światła.

## NX26.12.27.2

<!-- codex-changelog: 1f3c3a55176b374dec67bd506f2da695b4a8065a..7d78661d3d7de210e98b788c6d43c9a7f598ca04 -->
<!-- Commit 7d78661d opisano w NX26.12.27.1. Uwzględniono lokalną poprawkę formularza ekspanderów i zmianę BUILD_VERSION. Pominięto lokalny wybór flag. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Po zapisaniu ustawień pinów ekspanderów, w tym MCP23017, nadal można sprawdzić i zmienić poziom aktywny HIGH/LOW.

## NX26.12.27.1

<!-- codex-changelog: f4794a4176072e6ad9fa084c871566e19c43f056..1f3c3a55176b374dec67bd506f2da695b4a8065a -->
<!-- Commit 1f3c3a55 opisano w NX26.12.26.3. Uwzględniono lokalne poprawki SDM i zmianę BUILD_VERSION. Pominięto lokalny wybór flag. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Poprawki

- SDM72D-M V2 i nowy profil V1 z historią przekazują pobór i oddawanie energii do głównego kanału licznika SUPLA (`SUPLA_SDM`).
- Panel NX pokazuje energię łączną jako sumę trzech faz, choć aplikacja SUPLA może ją wyświetlać pod L1.

## NX26.12.26.3

<!-- codex-changelog: 6ba1ac73fce99d92b56d4b1f9775c6d21ff55f73..f4794a4176072e6ad9fa084c871566e19c43f056 -->
<!-- Commit f4794a41 opisano w NX26.12.26.2. Uwzględniono lokalne zmiany Lua i BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Skrypty Lua na ESP32 mogą wysyłać w tle zapytania HTTPS GET i POST, kodować parametry URL i odczytywać dane JSON.
- Skrypty mogą korzystać z lokalnej daty i godziny urządzenia.

## NX26.12.26.2

<!-- codex-changelog: c6ae788eaf922666102e0eaf8d3bf868e1df45c9..6ba1ac73fce99d92b56d4b1f9775c6d21ff55f73 -->
<!-- Commit 6ba1ac73 opisano w NX26.12.26.1. Uwzględniono lokalne zmiany limitu i przydziału kanałów HVAC, instrukcji oraz BUILD_VERSION. Pominięto lokalny wybór flag kompilacji. Przegląd kodu i symulacja bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Na ESP32 z `SUPLA_HVAC` można skonfigurować łącznie do sześciu termostatów na GPIO i ekspanderach, a po zajęciu kanałów 36–39 termostaty GPIO korzystają z wolnych numerów we wspólnej puli 97–111.

## NX26.12.26.1

<!-- codex-changelog: 4757ea4fadb40a0e442142d457b251e97333e62a..c6ae788eaf922666102e0eaf8d3bf868e1df45c9 -->
<!-- Commit c6ae788e opisano w NX26.12.23.3. Uwzględniono lokalną poprawkę dimmerów GPIO i zmianę BUILD_VERSION. Pominięto niezwiązane lokalne zmiany HVAC i flag kompilacji. Przegląd kodu i symulacja przydziału bez kompilacji i testów sprzętowych. -->

### Poprawki

- Kilka wyjść GPIO ustawionych jako „Ciepła biel” w jednej grupie ma teraz osobne kanały ściemniaczy w SUPLA Cloud i można nimi sterować wspólnym przyciskiem (`SUPLA_RGBW` i `SUPLA_BUTTON`).
- Przy uruchomieniu urządzenie rozdziela powielone numery kanałów oświetlenia w zapisanej konfiguracji, jeśli są dostępne wolne kanały.

## NX26.12.23.3

<!-- codex-changelog: 533a68933591cdc05f0f2deef85aef8fd69ab561..4757ea4fadb40a0e442142d457b251e97333e62a -->
<!-- Commit 4757ea4f opisano w NX26.12.23.2. Uwzględniono lokalną obsługę przycisku automatu schodowego, poprawkę konfliktu AM2301 i zmianę BUILD_VERSION. Pominięto lokalny wybór pozostałych flag. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- W trybie „Automat schodowy” kliknięcie przycisku GPIO przełącza światło, a przytrzymanie przez 2 sekundy włącza je na stałe do kolejnego kliknięcia (`SUPLA_BUTTON` i `SUPLA_RELAY`).
- Oba gesty sterują wszystkimi przekaźnikami GPIO w tej samej grupie, a przytrzymanie tego przycisku nie uruchamia trybu konfiguracji.

### Poprawki

- Usunięto konflikt nazwy `AM2301` z biblioteką DHT, który blokował kompilację z włączoną obsługą DHT22.

## NX26.12.23.2

<!-- codex-changelog: b64e8bae709d13d9bf0d4c522fbe6e95e4958001..533a68933591cdc05f0f2deef85aef8fd69ab561 -->
<!-- Commit 533a6893 opisano w NX26.12.23.1. Uwzględniono lokalną obsługę Si7021 Sonoff TH, mapowanie szablonów i zmianę BUILD_VERSION. Pominięto lokalny wybór pozostałych flag. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Jednoprzewodowa sonda Si7021 Sonoff TH udostępnia temperaturę i wilgotność na jednym kanale SUPLA (`SUPLA_SI7021_SONOFF`).

### Poprawki

- Po włączeniu obsługi Si7021 szablony Tasmota rozróżniają sondę Sonoff TH (kod `1248`) i DHT22 (kod `1216`).

## NX26.12.23.1

<!-- codex-changelog: c4209a8ab4bbf263edf0a022e034d2158875556f..b64e8bae709d13d9bf0d4c522fbe6e95e4958001 -->
<!-- Commit b64e8bae dotyczył wydania NX26.12.22.1. Uwzględniono lokalną obsługę SDM, poprawki po przeglądzie i zmianę BUILD_VERSION. Pominięto lokalny wybór pozostałych flag. Weryfikacja statyczna bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Dodano eksperymentalną obsługę do dziewięciu liczników jedno- i trójfazowych na jednej magistrali RS-485 z protokołem Modbus RTU (`SUPLA_SDM`).
- W panelu można wybrać profil SDM120, SDM220-Modbus, SDM220-Standard, SDM230, SDM630 V2, SDM630MCT V2, SDM72D-M V1 lub V2 oraz DDM18SD.
- Diagnostyka pozwala wymusić odczyt i sprawdzić czas od ostatniego pomiaru, błędy CRC oraz przekroczenia czasu odpowiedzi.
- Panel wymaga potwierdzenia zmiany modelu, która wpływa na układ kanałów, liczbę faz lub tryb pomiaru samej energii.
- Po utracie łączności z licznikiem SDM reguły ochrony wyjść otrzymują informację o nieważnym pomiarze chwilowym (`SUPLA_OUTPUT_PROTECTION`).

## NX26.12.22.1

<!-- codex-changelog: 79ad9549af8e90a6f5b3990bbceec0e005d8e9c2..c4209a8ab4bbf263edf0a022e034d2158875556f -->
<!-- Commit f9f0d57c dotyczył wydania NX26.12.21.1. Uwzględniono poprawkę GPIO z commita c4209a8a (SUPLA cad081f8) i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32 sterownik ustawia poziom wyłączenia przed włączeniem wyjść GPIO rolety, co ogranicza ryzyko krótkiego załączenia przekaźników przy starcie (`SUPLA_ROLLERSHUTTER`).
- Przy uruchamianiu sterownik pozostawia cewkę przekaźnika bistabilnego wyłączoną do czasu sprawdzenia, czy trzeba przełączyć styki.

## NX26.12.21.1

<!-- codex-changelog: 3671c922bdbc42fbea2052cd08cebc4634e4a6b3..79ad9549af8e90a6f5b3990bbceec0e005d8e9c2 -->
<!-- Blokadę wybranych przycisków z commita 2b145603 opisano w NX26.12.20.1. Uwzględniono poprawkę inicjalizacji rolet z commita 79ad9549 i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32 usunięto błąd, przez który oba przekaźniki rolety aktywne stanem niskim mogły pozostać włączone po starcie aż do połączenia z SUPLA (`SUPLA_ROLLERSHUTTER`).

## NX26.12.20.1

<!-- codex-changelog: ffb7e8449c69e66921e69fa4e86e0fd2431700d8..3671c922bdbc42fbea2052cd08cebc4634e4a6b3 -->
<!-- Blokadę grup z commita 3671c922 opisano w NX26.12.19.1. Uwzględniono lokalne zmiany wyboru przycisków, zapisu ustawień, tłumaczeń, instrukcji i BUILD_VERSION. Pominięto zmiany wyłącznie w builderze. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Tryb „Tylko wybrane” pozwala zablokować pojedyncze przyciski monostabilne bez blokowania pozostałych przycisków w grupie (`SUPLA_BUTTON_LOCK`, `SUPLA_BUTTON`).

## NX26.12.19.1

<!-- codex-changelog: a10fdecaaf9c9f2f52ca5c29ebc198319ee83981..ffb7e8449c69e66921e69fa4e86e0fd2431700d8 -->
<!-- Commit ffb7e844 opisano w NX26.12.17.1. Uwzględniono lokalną blokadę przycisków, tłumaczenia, instrukcję i BUILD_VERSION. Pominięto zmiany wyłącznie w builderze, w tym opis Wake-on-LAN. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- W aplikacji SUPLA każda grupa przycisków monostabilnych ma osobny włącznik blokady (`SUPLA_BUTTON_LOCK`, `SUPLA_BUTTON`).

## NX26.12.17.1

<!-- codex-changelog: d4828ef63bcafbd234c7346aa23fe9002902830f..a10fdecaaf9c9f2f52ca5c29ebc198319ee83981 -->
<!-- Commit a10fdeca opisano w NX26.12.16.1. Uwzględniono lokalne zmiany oświetlenia, przekaźników wirtualnych, kopii zapasowych, tłumaczeń, instrukcji i BUILD_VERSION. W opisie pominięto zmiany domyślnych flag kompilacji. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- W zakładce „Oświetlenie” można ustawić odstęp powtórzeń przy przytrzymaniu przycisku, krok jasności, czas płynnego przejścia i pauzę przed zmianą kierunku ściemniania przy minimum i maksimum (`SUPLA_RGBW`).
- Jeden przycisk może sterować przekaźnikami wirtualnymi i fizycznymi należącymi do tej samej grupy urządzeń (`SUPLA_VIRTUAL_RELAY`, `SUPLA_BUTTON`).

### Poprawki

- Błędne ustawienie przekaźnika wirtualnego blokuje zapis całej sekcji przekaźników wirtualnych.
- Kopie zapasowe obejmują również ustawienia oświetlenia i przekaźników wirtualnych przechowywane w osobnych plikach.

### Zmiany techniczne

- Nowy format ustawień przekaźników wirtualnych (`vRelay2`) zastępuje `vRelay1` bez automatycznego przenoszenia ustawień.

## NX26.12.16.1

<!-- codex-changelog: 10ed18d2b29757b39ac550c8bb98119910f900df..d4828ef63bcafbd234c7346aa23fe9002902830f -->
<!-- Commit d4828ef6 opisano w NX26.12.15.3. Wpis obejmuje lokalną obsługę sterowania przekaźnikami wirtualnymi z Lua, instrukcję i BUILD_VERSION. Pominięto lokalne zmiany grup przekaźników wirtualnych, ich konfiguracji i flag kompilacji. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Na ESP32 skrypty Lua mogą włączać i wyłączać przekaźniki wirtualne, gdy włączono opcje `SUPLA_LUA` i `SUPLA_VIRTUAL_RELAY`.

## NX26.12.15.3

<!-- codex-changelog: 31a78da4299946136953bf8461858762b6679bc5..10ed18d2b29757b39ac550c8bb98119910f900df -->
<!-- Commit 10ed18d2 opisano w NX26.12.15.2. Uwzględniono lokalne zmiany limitów Lua, komunikatów, instrukcji i BUILD_VERSION. Pominięto lokalne zmiany przekaźników wirtualnych i flag kompilacji. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Na ESP32 z włączoną opcją `SUPLA_LUA` zwiększono limity jednego skryptu z 8 do 16 aliasów i z 8 do 16 subskrypcji zmian.

## NX26.12.15.2

<!-- codex-changelog: 96e5ea938babac23c51ac59b76b6df09f291392b..31a78da4299946136953bf8461858762b6679bc5 -->
<!-- Commit 31a78da4 opisano w NX26.12.15.1. Uwzględniono lokalne zmiany obsługi czujników I2C, diagnostyki, szablonów JSON, instrukcji i BUILD_VERSION. Pominięto lokalną zmianę flagi SUPLA_SHT4X. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- W „Czujnikach I2C” można wybrać kilka czujników tego samego modelu według magistrali i adresu, a każdy otrzymuje własne kanały SUPLA.
- Na ESP32 z dwiema magistralami I2C można podłączyć dwie sondy o tym samym adresie, po jednej na każdej magistrali.
- Szablony JSON zapisują i odtwarzają magistralę, adres oraz kanały SUPLA każdego wybranego czujnika I2C.

## NX26.12.15.1

<!-- codex-changelog: 6a19a20aabdb73af5fc1f8de9ab1fcae468fbc49..96e5ea938babac23c51ac59b76b6df09f291392b -->
<!-- Commit ad537cd4 opisano w NX26.12.14.2. Uwzględniono lokalne zmiany DS18B20, formularzy konfiguracji, instrukcji i BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- W GUI NX można sparować czujnik DS18B20 i sprawdzić jego adres 1-Wire, GPIO oraz numer kanału do usunięcia w SUPLA Cloud (`SUPLA_DS18B20`).
- Skrypty Lua mogą reagować na stan ściemniaczy i kanałów RGBW, na przykład sterując wspólnym przekaźnikiem zasilania (`SUPLA_LUA`, `SUPLA_RGBW`).

### Poprawki

- W trybie konfiguracji podstawowe pola Wi-Fi i SUPLA są teraz na górze strony głównej.

## NX26.12.14.2

<!-- codex-changelog: de8ef4340b2fa2b3e78775297321a248f1c5a2bd..6a19a20aabdb73af5fc1f8de9ab1fcae468fbc49 -->
<!-- Commit 1359ee46 opisano w NX26.12.14.1. Uwzględniono lokalne zmiany parametrów I/O, oświetlenia, instrukcji i BUILD_VERSION. Pominięto lokalne zmiany Lua i flag kompilacji. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- W zakładce „Oświetlenie” (`SUPLA_RGBW`) można ustawić zakresy jasności i częstotliwość PWM dla GPIO i PCA9685.

### Poprawki

- Parametry I/O mają spójne nagłówki grup, a przy oświetleniu widać przypisane piny zamiast numeru kanału.
- Na ESP32-S2 zmniejszono bufory TLS.

## NX26.12.14.1

<!-- codex-changelog: ac56d990ab931a8e4ec9623f6ec2018c6b76693b..de8ef4340b2fa2b3e78775297321a248f1c5a2bd -->
<!-- Commit końcowy opisano w NX26.12.13.3. Nowy wpis obejmuje lokalne zmiany Lua, Linków bezpośrednich, alertu Buildera, instrukcji i BUILD_VERSION. Lokalny zestaw flag poza wydaniem. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Lua uruchamia skrypt po obsłużeniu żądania HTTP i pozwala go zatrzymać także podczas oczekiwania na wynik.
- W Lua można odczytywać kanały Linków bezpośrednich, a edytor otwiera wyłącznie bieżący skrypt.
- Instrukcje i opis limitów Lua są dostępne przy opcji `SUPLA_LUA` w Builderze.
- Na ESP32-S2 Linki bezpośrednie czytają odpowiedź porcjami, raz ponawiają przerwane zestawianie TLS po EOF i sygnalizują wyłączoną weryfikację certyfikatu.

## NX26.12.13.3

<!-- codex-changelog: 43dfe5e525a35d032fd06092addee614e03aaa5c..ac56d990ab931a8e4ec9623f6ec2018c6b76693b -->
<!-- Uwzględniono lokalne poprawki uruchamiania Lua i wyświetlania pamięci oraz zmianę BUILD_VERSION. Zmianę nazw plików Lua opisano w NX26.12.13.2. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Szablony JSON pozwalają przenosić ustawienia Wi-Fi i SUPLA, a przy eksporcie pole hasła Wi-Fi pozostaje puste.

### Konfiguracja

- Strona **Łączność** łączy ustawienia Wi-Fi, Ethernetu, SUPLA i usług sieciowych w osobnych zakładkach.
- Ujednolicono zakładki w Narzędziach oraz w ustawieniach GPIO, ekspanderów, wyświetlaczy, Zigbee i skryptów Lua.

### Poprawki

- Na ESP32 z opcją `SUPLA_LUA` sprawdzanie i uruchamianie skryptów wymaga mniej wolnej pamięci, a komunikaty błędów dokładniej wskazują przyczynę problemu.
- Strona główna ESP32 pokazuje ilość wolnej pamięci i rozmiar największego wolnego bloku osobno dla DRAM i dostępnej PSRAM.

## NX26.12.13.2

<!-- codex-changelog: dde16d863a9e163385a80f18444185f122767bcb..43dfe5e525a35d032fd06092addee614e03aaa5c -->
<!-- Funkcje Lua z tego zakresu opisano w NX26.12.13.1. Uwzględniono lokalną zmianę nazw plików Lua, odwołań do nich i BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Źródła Lua mają teraz rozszerzenie `.h`, aby generator Arduino dołączał je do projektu ESP32 z opcją `SUPLA_LUA`.

## NX26.12.13.1

<!-- codex-changelog: 3c42dcd3a8f266a4655d73b616c03422dafbe85a..dde16d863a9e163385a80f18444185f122767bcb -->
<!-- Zmiany DS18B20 z tego zakresu opisano w NX26.12.11.4. Uwzględniono lokalne zmiany Lua i BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Na ESP32 z opcją `SUPLA_LUA` można tworzyć, sprawdzać i uruchamiać lokalny skrypt Lua w zakładce Integracje.
- Skrypt może odczytywać kanały GPIO, I²C, Zigbee i ekspanderów oraz sterować przekaźnikami GPIO i ekspanderów.
- Automatyzacje mogą reagować na zmiany pomiarów, wykonywać opóźnione akcje i wysyłać powiadomienia push przez SUPLA Cloud.
- Symulacja pozwala sprawdzić reakcje skryptu bez sterowania urządzeniami i wysyłania powiadomień.
- Wyszukiwarka kanałów pozwala wstawiać odwołania do edytora i kopiować listę kanałów z przykładami dla ChatGPT.
- Zapisany skrypt domyślnie uruchamia się po restarcie urządzenia, a autostart można wyłączyć w edytorze.
- Kopia zapasowa obejmuje bieżącą i poprzednią wersję skryptu wraz z ustawieniami autostartu.

## NX26.12.11.4

<!-- codex-changelog: 9bb458f4d5fca1c8c531051f9dafcbb3e131ef74..3c42dcd3a8f266a4655d73b616c03422dafbe85a -->
<!-- Zmiany TLS z tego zakresu opisano w NX26.12.11.3. Uwzględniono lokalne zmiany DS18B20 i BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Nazwa czujnika DS18B20 wysyłana do SUPLA Cloud zawiera numer GPIO jego magistrali 1-Wire.
- Podczas parowania DS18B20 na wielu magistralach log pokazuje liczbę wykrytych urządzeń i wskazuje magistralę, na której nie udało się dodać czujnika.

## NX26.12.11.3

<!-- codex-changelog: 96daadc3b73d887872cb55011cef8897f4be689a..9bb458f4d5fca1c8c531051f9dafcbb3e131ef74 -->
<!-- Uwzględniono lokalne zmiany alokatora mbedTLS, profilu S3 w builderze, wycofanie wyboru CA i zmianę BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32-S3 z Arduino Core 3.x i aktywną PSRAM mbedTLS kieruje duże alokacje najpierw do PSRAM.
- Linki bezpośrednie HTTPS na ESP32-S2 i ESP32-C3 ponownie korzystają z obu zaufanych certyfikatów CA w jednej próbie połączenia.

## NX26.12.11.2

<!-- codex-changelog: d2e0c8bfba1f0c302410f1a1cc2f5c787c6e852a..96daadc3b73d887872cb55011cef8897f4be689a -->
<!-- Poprawkę Zigbee z tego zakresu opisano w NX26.12.11.1. Uwzględniono lokalną zmianę obsługi HTTPS i BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Na ESP32-S2 i ESP32-C3 linki bezpośrednie HTTPS używają ostatniego skutecznego certyfikatu CA dla danego linku, a po błędzie weryfikacji ponawiają połączenie z drugim CA.

## NX26.12.11.1

<!-- codex-changelog: b115a9fbe0accaae6951a2a240d0369ad014deff..d2e0c8bfba1f0c302410f1a1cc2f5c787c6e852a -->
<!-- Poprawkę DS18B20 z tego zakresu opisano już w NX26.12.09.1. Uwzględniono lokalną poprawkę Zigbee i zmianę BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Po restarcie bramki Zigbee kanał sabotażu odzyskuje dostępność po nawiązaniu kontaktu z czujnikiem, a odczyt jego aktualnego stanu jest ponawiany z automatycznym rozpoznawaniem obsługi IAS Zone i atrybutu producenta.

## NX26.12.09.1

<!-- codex-changelog: 22be822efa87859e90b2455c16424915d5cc5289..b115a9fbe0accaae6951a2a240d0369ad014deff -->
<!-- Uwzględniono także lokalną poprawkę DS18B20 i zmianę BUILD_VERSION. Bez kompilacji i testów sprzętowych. -->

### Poprawki

- Parowanie DS18B20 wyszukuje czujniki na wszystkich skonfigurowanych pinach GPIO, a po restarcie odczyty są wznawiane na właściwych magistralach.

## NX26.12.08.1

<!-- codex-changelog: e9f8adc21e8f7b9ed1542e48adcd6543abe36b1d..22be822efa87859e90b2455c16424915d5cc5289 -->
<!-- Zakres obejmuje cztery nowe commity tematyczne i lokalną zmianę BUILD_VERSION. Wcześniejsze poprawki Wi-Fi opisano w NX26.12.05.1. Bez kompilacji i testów sprzętowych. -->

### Nowe funkcje

- Wake-on-LAN obsługuje do ośmiu komputerów z osobnymi kanałami furtki i ponawia wysyłkę po błędzie rozgłoszenia UDP na ESP32. Poprzedni wpis komputera wymaga ponownego wprowadzenia.

### Poprawki

- ESP8266 pomija automatyczny skan Wi-Fi przy wejściu w tryb konfiguracji i obsługuje skan na żądanie przez Improv.
- Skaner I2C rozpoznaje czujniki TMP102 pod adresami od `0x48` do `0x4B`.
- Po restarcie bramka Zigbee ponawia odczyt stanu sabotażu do czasu uzyskania raportu z czujnika.

## NX26.12.05.1

<!-- codex-changelog: 0219a87a325eb5ecf046be8d9b3f356741c655d5..e9f8adc21e8f7b9ed1542e48adcd6543abe36b1d -->
<!-- Zakres obejmuje lokalne poprawki w device_utils.cpp i zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Usprawniono ponowne łączenie Wi-Fi na ESP8266 i przywracanie parametrów radiowych na ESP32 bez Zigbee oraz rozszerzono diagnostykę połączeń obu platform.

## NX26.12.04.2

<!-- codex-changelog: ebc73c64f87d5370832d72e320c9cf286a962e1f..0219a87a325eb5ecf046be8d9b3f356741c655d5 -->
<!-- Zakres obejmuje zmianę ustawień ST7796 i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- W ustawieniach wyświetlacza ST7796 można włączyć odwrócenie kolorów (`SUPLA_TFT_ILI9341`).

## NX26.12.04.1

<!-- codex-changelog: 1de88e1b218f28cd71ff2b13f89e41cafaf09b5d..ebc73c64f87d5370832d72e320c9cf286a962e1f -->
<!-- Zakres obejmuje zapisane zmiany funkcjonalne i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- W sekcji Dodatkowe można skonfigurować przełącznik SUPLA do wybudzania komputera przez Wake-on-LAN (`SUPLA_WAKE_ON_LAN`).
- W ustawieniach I2C można wybrać do czterech czujników TMP102 na każdej magistrali, z osobnym kanałem SUPLA dla każdego czujnika (`SUPLA_TMP102`).

## NX26.12.03.1

<!-- codex-changelog: 27de9e7a4a1903cf82e03842ab2afc8b77cd224f..1de88e1b218f28cd71ff2b13f89e41cafaf09b5d -->
<!-- Zakres obejmuje zapisane zmiany i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Na ekranie TFT można wybrać ikonę kafelka kanału binarnego, a kolejne kafelki w konfiguracji oddziela linia (`SUPLA_TFT_ILI9341`).
- Dodano cztery profile Zigbee, w tym SNZB-04P z domyślnym kanałem sabotażu. Eksport i import profili przenoszą wybór tego kanału (`SUPLA_ZIGBEE`).

### Poprawki

- Kanały Zigbee o wspólnym adresie IEEE trafiają do jednej grupy w SUPLA. Firmware migruje zapisane mapowania, a panel pozwala usunąć wszystkie kanały urządzenia jednym przyciskiem (`SUPLA_ZIGBEE`).

## NX26.12.02.2

<!-- codex-changelog: c0e65a1120692136ea0c3a9f793aec2d5151f1c0..27de9e7a4a1903cf82e03842ab2afc8b77cd224f -->
<!-- Zakres obejmuje zapisane zmiany i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano gotowy szablon Shelly 1PM Gen3 z licznikiem BL0942 na 9600 baud.

### Poprawki

- Kreator Zigbee domyślnie zaznacza dodatkowy kanał po wykryciu sabotażu, gdy źródłem binarnym jest IAS Zone Status.

## NX26.12.02.1

<!-- codex-changelog: 353e0418c8c3d551f04bc4302a61192e5f2b9c96..c0e65a1120692136ea0c3a9f793aec2d5151f1c0 -->
<!-- Wpis uzupełniono bez zmiany BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- DS18B20 zachowuje ostatni pomiar przy chwilowych błędach komunikacji i przechodzi w stan niedostępny po czterech kolejnych błędach odczytu.
- Wejście w tryb konfiguracji przyciskiem GPIO lub drabinki rezystorowej respektuje ustawiony gest przytrzymania przez 5 sekund.
- Funkcje GPIO pozwalają wybrać wariant BL0942 RX, w tym 9600 baud dla Shelly.
- Status Direct Link na ESP32 pokazuje kod błędu TLS i wyróżnia brak pamięci podczas negocjacji.

## NX26.11.30.1

<!-- codex-changelog: 9a70e4abcadd0312d1abf8cb3ec5aeb5a9ea2f8e..353e0418c8c3d551f04bc4302a61192e5f2b9c96 -->
<!-- Zakres obejmuje zapisane poprawki i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Przytrzymanie przycisku dimmera na GPIO zmienia jasność od poziomu ustawionego w aplikacji.
- ESP32 z dwoma kontrolerami I2C obsługuje drugą magistralę również bez włączonej obsługi ekspanderów.
- Tryb konfiguracji wysyła angielskie komunikaty wymagane przez kreator SUPLA Android.
- Wyrównano wskazania termostatu w układzie dwóch kafelków i poprawiono proporcje widoku pełnoekranowego na TFT ST7796.
- Uporządkowano konfigurację urządzeń Zigbee i dodano obsługę osobnego sygnału sabotażu w zgodnych czujnikach.

## NX26.11.29.3

<!-- codex-changelog: 87b7f5ff4f3aed745f64e9f1ee7d57b46e0fc1c7..9a70e4abcadd0312d1abf8cb3ec5aeb5a9ea2f8e -->
<!-- Uwzględniono lokalne zmiany Zigbee i BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Ulepszenia

- Ulepszono konfigurację urządzeń Zigbee i obsługę sabotażu.

## NX26.11.29.2

<!-- codex-changelog: ad111e1ca23c413761ed17aa419705b02bf5dffa..87b7f5ff4f3aed745f64e9f1ee7d57b46e0fc1c7 -->
<!-- Kanał sabotażu Zigbee opisano w NX26.11.29.1. Uwzględniono lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano pomiar temperatury czujnikiem TMP102 pod adresami `0x48–0x4B`.
- Dodano zapis stanu urządzenia w pamięci FRAM MB85RC64TA.
- Skaner I²C rozpoznaje MB85RC64TA.

## NX26.11.29.1

<!-- codex-changelog: 8e9a373510518319166460d9fe147059ef23d5a6..ad111e1ca23c413761ed17aa419705b02bf5dffa -->
<!-- Poprawkę uczenia gestów opisano w poprzednim wydaniu. Ten wpis obejmuje lokalne zmiany Zigbee i BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Przy dodawaniu czujnika Zigbee IAS Zone można utworzyć osobny kanał SUPLA dla sygnału sabotażu.

## NX26.11.28.1

<!-- codex-changelog: 37796d07e451756370f381cb40c7a462d8260f89..8e9a373510518319166460d9fe147059ef23d5a6 -->
<!-- Zakres Git obejmuje metadane poprzedniego wydania. Nowy wpis opisuje lokalną poprawkę Zigbee i zmianę BUILD_VERSION. Bez kompilacji i testu na urządzeniu. -->

### Poprawki

- Poprawiono rozpoznawanie gestów podczas uczenia przycisków Zigbee.

## NX26.11.27.3

<!-- codex-changelog: fc5468172da738cbd84fe5b6f79e19453195b40d..37796d07e451756370f381cb40c7a462d8260f89 -->
<!-- Zmiany PCA9685 opisano w NX26.11.27.2. Wpis obejmuje poprawkę licznika impulsów i lokalną zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Strona główna wyświetla liczbę zliczonych impulsów dla kanału licznika impulsów.

## NX26.11.27.2

<!-- codex-changelog: 029486e021b93d9a22563031d354a99fda3af9ff..fc5468172da738cbd84fe5b6f79e19453195b40d -->
<!-- Zmiany z zakresu Git opisano w NX26.11.27.1. Ten wpis obejmuje lokalną obsługę HVAC i rolet na PCA9685 oraz zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- PCA9685 obsługuje wyjścia termostatów i rolet w trybie włącz/wyłącz, odpowiednio z `SUPLA_HVAC` i `SUPLA_ROLLERSHUTTER`.

## NX26.11.27.1

<!-- codex-changelog: 91c621a8adca7b0e9f743b367e54b6359e9ab07a..029486e021b93d9a22563031d354a99fda3af9ff -->
<!-- Zmiany do 094f01370b1cd1472b55d019832ecfd865e5901f opisano w NX26.11.26.4. Wpis obejmuje także lokalne zmiany katalogu i widoku Zigbee. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Do firmware’u dołączono katalog 33 profili Zigbee, w tym piloty Tuya, czujniki i gniazdka z pomiarem energii.
- Dodanie lub edycja nauczonych przycisków automatycznie zapisuje profil modelu.

### Poprawki

- Gdy odpytywanie pilota jeszcze trwa, kreator korzysta z liczby przycisków zapisanej w gotowym profilu.
- Uporządkowano podgląd Zigbee, pokazując wbudowane profile i zwijając listę kanałów SUPLA.

## NX26.11.26.4

<!-- codex-changelog: 3d68fbff0aead84753c7e9577f0843d05a096b47..91c621a8adca7b0e9f743b367e54b6359e9ab07a -->
<!-- Różnice z zakresu Git opisano w NX26.11.26.3. Wpis obejmuje lokalne zmiany Zigbee i BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Nauka przycisków Zigbee uwzględnia liczbę zgłoszonych endpointów, pokazuje odebraną sygnaturę i pozwala dodać do SUPLA tylko potwierdzone gesty.
- Gotowy profil można zastosować jednym przyciskiem, a sekcja przenoszenia profili znajduje się na dole strony Zigbee.
- Uproszczono widok konfiguracji Zigbee i zachowano pozycję przewinięcia podczas odświeżania.

## NX26.11.26.3

<!-- codex-changelog: 42ff3e40a65f556fc239dc3d43f029ea8a304852..3d68fbff0aead84753c7e9577f0843d05a096b47 -->
<!-- Zakres Git obejmuje poprzednie wydanie. Wpis opisuje lokalną poprawkę kompilacji oraz podbicie BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Dodano brakujący nagłówek, który blokował kompilację konfiguracji Zigbee na ESP32-C6 bez obsługi przekaźników i RGBW.

## NX26.11.26.2

<!-- codex-changelog: 2b6c932a2aa7b4c82fb59b43486fca3a96017b76..42ff3e40a65f556fc239dc3d43f029ea8a304852 -->
<!-- Zmiany do d5f8fee838cc20389feda08a9ba3da00e30eb9bb opisano w NX26.11.26.1. Ten wpis obejmuje kolejny commit oraz lokalne podbicie BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Przekaźniki ekspanderów można wybrać jako cele sterowania lokalnego Zigbee i RF433, także bez przypisania do grupy.
- W RF433 wybór kanału przekaźnika lub RGBW zastępuje sterowanie grupowe, w tym dotychczasowe akcje rolet, a zapamiętane kody pilotów pozostają dostępne.

## NX26.11.26.1

<!-- codex-changelog: 99fb605b93290b87d5bf23f8fe460338d4d7349a..2b6c932a2aa7b4c82fb59b43486fca3a96017b76 -->
<!-- Kalibrację CSE7761 z zakresu Git opisano w NX26.11.25.5. Wpis obejmuje także lokalne zmiany Zigbee i BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano profile Zigbee z podglądem, importem i eksportem JSON oraz zachowaniem mapowań po usunięciu urządzenia.
- Dodano gotowe mapowania dla wybranych pilotów Tuya i podpowiedź ustawienia licznika przy dodawaniu kolejnego zgodnego gniazdka.
- PCA9685 obsługuje wyjścia przekaźnikowe i dodatkowe układy PWM, w tym pojedyncze wyjścia.

### Poprawki

- Uzupełniono polskie tłumaczenie strony Zigbee, dodano kończenie parowania bez przeładowania formularza i poprawiono odczyt baterii.

## NX26.11.25.5

<!-- codex-changelog: 664de1b39dcd51e9f9dcb87cc8913bbf72cd942a..99fb605b93290b87d5bf23f8fe460338d4d7349a -->
<!-- Obsługę POWCT z zakresu Git opisano w NX26.11.25.4. Ten wpis obejmuje lokalną kalibrację CSE7761 i zmianę BUILD_VERSION. Przeniesienie punktu rosy i indeksu cieplnego do sekcji Inne dotyczy tylko buildera. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- W menu Kalibracja energii dodano niezależną korektę prądu i mocy dla każdego wejścia pomiarowego CSE7761, także w Sonoff POWCT i Dual R3.

## NX26.11.25.4

<!-- codex-changelog: a833f52edd31930b6515d715a92d2cfc9d9c7066..664de1b39dcd51e9f9dcb87cc8913bbf72cd942a -->
<!-- Poprawki TFT z zakresu Git opisano w NX26.11.25.3. Ten wpis obejmuje lokalną obsługę POWCT, szablon i zmianę BUILD_VERSION. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano obsługę Sonoff POW Ring (POWCT) na ESP32 z jednym kanałem pomiarowym SUPLA, pomiarem energii pobranej i oddanej oraz szablonem GPIO licznika i wyświetlacza (`SUPLA_CSE7761`, `SUPLA_TM1621` dla LCD).

## NX26.11.25.3

<!-- codex-changelog: 7bb418a20944163cc58174b361c97790c4e662b6..a833f52edd31930b6515d715a92d2cfc9d9c7066 -->
<!-- Zmiany z porównania Git opisano w NX26.11.25.2. Nowy wpis obejmuje lokalne poprawki TFT i zmianę BUILD_VERSION. Pominięto cofniętą zmianę Direct Links. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Na ekranie TFT powiększono podpisy i jednostki na kafelkach, ujednolicono rozmiar odczytów faz i przeznaczono więcej miejsca na wartości obok długich nazw kanałów.

## NX26.11.25.2

<!-- codex-changelog: 5bdeaf94d54ddc0240f8deba8ed3fda6e6426aba..7bb418a20944163cc58174b361c97790c4e662b6 -->
<!-- Poprawki z zakresu Git opisano w NX26.11.25.1. Ten wpis obejmuje lokalną obsługę liczników impulsów, zmianę nazwy pliku RCSwitch i BUILD_VERSION. Pominięto instrukcje agenta i ustawienie domyślnej flagi kompilacji. Bez kompilacji firmware. -->

### Nowe funkcje

- Dodano liczniki impulsów na GPIO z importem i eksportem szablonów Tasmota (`SUPLA_IMPULSE_COUNTER`).

### Poprawki

- Zmieniono rozszerzenie pliku RCSwitch na `.h` na potrzeby buildera firmware z RF 433 MHz.

## NX26.11.25.1

<!-- codex-changelog: e638193fb14f21b1719f169f423f9a266dd52f7e..5bdeaf94d54ddc0240f8deba8ed3fda6e6426aba -->
<!-- Poprawkę z zakresu Git opisano w NX26.11.24.1. Ten wpis obejmuje lokalne zmiany obsługi przycisków i BUILD_VERSION. Bez kompilacji firmware. -->

### Poprawki

- Kanał Action Trigger przycisku pilota 433 MHz wskazuje powiązany kanał urządzenia także wtedy, gdy kilka przycisków ma tę samą grupę i funkcję.
- Po zmianie grupy lub funkcji przycisku pilota konfigurator wyświetla komunikat o wymaganym restarcie.

## NX26.11.24.1

<!-- codex-changelog: 62c532346885cae03390a9be18c9b5235b76944c..e638193fb14f21b1719f169f423f9a266dd52f7e -->
<!-- Zakres Git obejmuje obsługę RF 433 MHz. Uwzględniono również lokalną poprawkę przycisków rolet i zmianę BUILD_VERSION. Poprawkę importu GPIO opisano w NX26.11.22.4. Pominięto zmiany domyślnych flag kompilacji. Bez kompilacji firmware i testów na urządzeniu. -->

### Nowe funkcje

- W wersjach z `SUPLA_RF433` można zapisać do 16 przycisków pilotów 433 MHz ze stałym kodem. Każdy przycisk ma własny kanał Action Trigger i może sterować przypisaną grupą. Kopia zapasowa urządzenia obejmuje także zapisane przyciski.
- Dodano szablony dla Sonoff RF Bridge R2 w wersjach sprzętowych V1.0, V2.0 i V2.2.

### Poprawki

- Przyciski monostabilne góra/dół dla rolet i żaluzji podłączone do GPIO lub drabinki rezystorowej rozpoznają kliknięcie i przytrzymanie także bez zapisanych parametrów. Domyślny czas wielokliku wynosi 0,3 s, a przytrzymania 0,7 s.

## NX26.11.22.4

<!-- codex-changelog: 74db0564b14153bac99e648dd5c3c6b912c6aa3a..62c532346885cae03390a9be18c9b5235b76944c -->
<!-- Zmiany z podanego zakresu opisano w NX26.11.22.3. Ten wpis obejmuje lokalną poprawkę ponownego importu GPIO i zmianę BUILD_VERSION. Pominięto lokalne flagi kompilacji. Symulacja w Node.js przeszła. Bez kompilacji firmware. -->

### Poprawki

- Ponowny import szablonu GPIO zachowuje numery kanałów SUPLA dla tych samych pinów, funkcji i grup, o ile nie kolidują z innymi przypisaniami. Zapobiega to rejestrowaniu dodatkowego Action Triggera dla tego samego przycisku.

## NX26.11.22.3

<!-- codex-changelog: 600cd3394cd2a8ede9c30a039a463904321c62ab..74db0564b14153bac99e648dd5c3c6b912c6aa3a -->
<!-- Uwzględniono lokalne poprawki przydziału kanałów i importu GPIO oraz zmianę BUILD_VERSION. Pominięto lokalne flagi kompilacji. Bez kompilacji firmware. -->

### Poprawki

- Piny CF, CF1 i SEL liczników HLW8012 / BL0937 współdzielą jeden kanał SUPLA przy edycji GPIO i imporcie szablonu. Import zachowuje dotychczasowy numer kanału licznika, jeśli jest dostępny.
- Gdy podczas importu szablonu GPIO zabraknie wolnych kanałów SUPLA, urządzenie zgłasza błąd i zachowuje poprzednią konfigurację GPIO.

## NX26.11.22.2

<!-- codex-changelog: d235b05684de1f34cd2bdfa5a2fc5719c87a6c9a..600cd3394cd2a8ede9c30a039a463904321c62ab -->
<!-- Lokalnie podbito BUILD_VERSION i dodano ten wpis. Pominięto lokalną zmianę flagi SUPLA_CSE7766. Symulacja kalibracji w Node.js przeszła. Bez kompilacji firmware. -->

### Poprawki

- Kalibracja HLW8012 / BL0937 zapisuje korektę mocy i napięcia także przy chwilowym braku odczytu prądu.

## NX26.11.22.1

<!-- codex-changelog: 3d114c7de027570214dcdabaaf0a7842a9afb7e0..d235b05684de1f34cd2bdfa5a2fc5719c87a6c9a -->
<!-- Lokalnie podbito BUILD_VERSION i dodano ten wpis. Pominięto aktualizację opisów w Builderze. Test profili TM1621 przeszedł. Bez kompilacji firmware. -->

### Nowe funkcje

- Liczniki CSE7766 / CSE7759B obsługują kalibrację mocy czynnej w menu „Kalibracja energii”. Współczynnik jest wyliczany z mocy wzorcowej i zapisywany na stałe.

## NX26.11.21.3

<!-- codex-changelog: 41f57ca953b742a052551f07a79c7cce61042be4..3d114c7de027570214dcdabaaf0a7842a9afb7e0 -->
<!-- Lokalnie podbito BUILD_VERSION i dodano ten wpis. Bez kompilacji firmware. -->

### Poprawki

- Informacje o urządzeniu pokazują liczbę udanych zapisów EEPROM od restartu.

## NX26.11.21.2

<!-- codex-changelog: 9f34375df8ccdbe016b27834fdde7a1530504e15..41f57ca953b742a052551f07a79c7cce61042be4 -->
<!-- Lokalnie podbito BUILD_VERSION i dodano ten wpis. Bez kompilacji firmware. -->

### Poprawki

- Odstęp między zapisami EEPROM jest widoczny w informacjach o urządzeniu pod statystykami pamięci. Wartość aktualizuje się po odświeżeniu strony.

## NX26.11.21.1

<!-- codex-changelog: e07e4fc4625adc43ea6bd80ce7f430bd636994e7..9f34375df8ccdbe016b27834fdde7a1530504e15 -->
<!-- Lokalnie podbito BUILD_VERSION i dodano ten wpis. Pominięto aktualizację opisu w Builderze. Bez kompilacji firmware. -->

### Nowe funkcje

- LCD TM1621 przełącza co 10 sekund dostępne pomiary z kanałów SUPLA, także z Direct Links. POW Elite pokazuje również napięcie i prąd z wbudowanego licznika.
- Na stronie głównej urządzeń z obsługiwanym licznikiem energii widać odstęp między dwoma ostatnimi udanymi zapisami EEPROM.

## NX26.11.20.1

<!-- codex-changelog: 6c30c22a9bc5c1f16450efe1793c166f820d9f2e..e07e4fc4625adc43ea6bd80ce7f430bd636994e7 -->
<!-- Lokalnie podbito BUILD_VERSION i dodano ten wpis. Pominięto instrukcje dla agenta. Bez kompilacji firmware. -->

### Nowe funkcje

- Dotknięcie kafelka na ekranie TFT przełącza również przekaźniki podłączone przez ekspander.

### Poprawki

- Licznik wyzwala zapis do flash po przyroście co najmniej 10 Wh na jednym kanale i upływie 30 minut od ostatniego udanego zapisu. Wcześniejszy zapis stanu przekaźnika utrwala też bieżącą energię.
- HLW8012 i CSE7766 naliczają energię również przy wyłączonym przekaźniku.

## NX26.11.19.4

<!-- codex-changelog: ccccda61b55e1e76f7c9dd5beed3999a5327f214..6c30c22a9bc5c1f16450efe1793c166f820d9f2e -->
<!-- Zakres obejmuje zmiany od końca poprzedniego wpisu do HEAD. Lokalnie podbito BUILD_VERSION i dodano ten wpis. Pominięto zmiany narzędziowe i flagi kompilacji. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Skaner I2C pokazuje nazwę wykrytego zegara DS1307, a GUI wyjaśnia jego automatyczny start i synchronizację czasu z SUPLA.
- Wyświetlacz ST7796 pracuje z zegarem SPI 20 MHz, a dotyk jest sprawdzany również podczas odświeżania ekranu.
- Ujednolicono nazwy szablonów urządzeń i usunięto część pozycji z katalogu.

## NX26.11.19.3

<!-- codex-changelog: 26b65c4134623b0468724cd3060e83f5d9c8c37c..ccccda61b55e1e76f7c9dd5beed3999a5327f214 -->
<!-- Zakres obejmuje aktualizację wersji definicji Buildera. Lokalnie uwzględniono BUILD_VERSION NX26.11.19.3 i deklaracje opcjonalnych flag w platformio.ini. Zmiany flag pominięto jako techniczne. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Poprawiono odświeżanie listy opcji firmware w Builderze.

## NX26.11.19.2

<!-- codex-changelog: 6eb4c7963d4a2d46a57eb6e8839c17e02a7bad22..26b65c4134623b0468724cd3060e83f5d9c8c37c -->
<!-- Lokalnie zaktualizowano BUILD_VERSION i ten wpis. -->

### Nowe funkcje

- Sonoff THR316D pokazuje na wbudowanym ekranie temperaturę z sondy WTS01.
- Sonoff POWR316D pokazuje na wbudowanym ekranie zużycie energii (kWh) i bieżącą moc (W).

### Poprawki

- Poprawiono odtwarzanie stanu licznika energii CSE7766 po ponownym uruchomieniu urządzenia.

## NX26.11.19.1

<!-- codex-changelog: a00cf69ae3f720a8d83f39b2a6d223be599ee5ba..6eb4c7963d4a2d46a57eb6e8839c17e02a7bad22 -->
<!-- Opis oparto na różnicach w kodzie. Uwzględniono lokalną zmianę BUILD_VERSION i ten wpis. Pominięto przygotowanie poprzedniego wydania. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano zegar RTC DS1307 (`SUPLA_DS1307`) pod adresem `0x68` na magistrali I2C 1. Czas zapisany w zegarze jest odczytywany przy starcie i dostępny m.in. na OLED i TFT przed połączeniem z serwerem. Synchronizacja z SUPLA aktualizuje RTC.
- W **I2C Diagnostics** można sprawdzić, czy odczytano czas z DS1307 przy starcie, czy zegar czeka na synchronizację oraz czy zapis czasu się powiódł. Diagnostyka pokazuje również błędy odczytu i zapisu.

## NX26.11.18.5

<!-- codex-changelog: 808933ec0228784d4555fa8863ae1e317a0c673f..a00cf69ae3f720a8d83f39b2a6d223be599ee5ba -->
<!-- Opis oparto na różnicach w kodzie. Uwzględniono lokalną zmianę BUILD_VERSION i ten wpis. Pominięto przygotowanie poprzedniego wydania. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Na 4-calowym ST7796 (`SUPLA_TFT_ILI9341`) firmware kończy zapis pikseli przed odczytem XPT2046 na wspólnej magistrali SPI. Zmiana ma ograniczyć kreski we wszystkich widokach, w tym na liście ośmiu pozycji i na ekranie termostatu.

## NX26.11.18.4

<!-- codex-changelog: b6460aa8ff1be2320b56247dfe870191c8dfc128..808933ec0228784d4555fa8863ae1e317a0c673f -->
<!-- Opis oparto na różnicach w kodzie. Uwzględniono lokalną zmianę BUILD_VERSION i ten wpis. Pominięto przygotowanie poprzedniego wydania. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Na 4-calowym ST7796 (`SUPLA_TFT_ILI9341`) obniżono prędkość SPI ekranu z 20 do 10 MHz, gdy ekran i aktywny dotyk XPT2046 korzystają ze wspólnej magistrali. Zmiana ma ograniczyć paski pod tekstem przy włączonym dotyku.

## NX26.11.18.3

<!-- codex-changelog: d91e0fcb034164ef3fcc96e3f4e003f053dd8653..b6460aa8ff1be2320b56247dfe870191c8dfc128 -->
<!-- Opis oparto na różnicach w kodzie. Uwzględniono lokalną zmianę BUILD_VERSION i ten wpis. Pominięto przygotowanie poprzedniego wydania. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Na 4-calowym wyświetlaczu ST7796 (`SUPLA_TFT_ILI9341`) odczyt dotyku odbywa się po przesłaniu całego wiersza. Zmiana ma ograniczyć artefakty obrazu przy włączonym dotyku.

## NX26.11.18.2

<!-- codex-changelog: 40b03293cf85e957e70468a71b5991b4eb36a8ef..d91e0fcb034164ef3fcc96e3f4e003f053dd8653 -->
<!-- Opis oparto na różnicach w kodzie. Uwzględniono lokalną zmianę BUILD_VERSION i ten wpis. Pominięto przygotowanie poprzedniego wydania. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Poprawiono czytelność nazw i wartości w układzie ośmiu pozycji na TFT (`SUPLA_TFT_ILI9341`). Na 4-calowym ST7796 obszar rysowania obejmuje pełny wiersz, dzięki czemu dolne fragmenty liter, np. `p` i `y`, mieszczą się na ekranie.
- Zmieniono ustawienie inwersji kolorów dla 4-calowego ST7796, aby przywrócić ciemne tło na panelach wyświetlających odwrócone kolory.

## NX26.11.18.1

<!-- codex-changelog: d2954101315e2d832bab8f5738f7a3dca9bb1025..40b03293cf85e957e70468a71b5991b4eb36a8ef -->
<!-- Opis oparto na różnicach w kodzie. Zakres obejmuje również lokalną zmianę BUILD_VERSION i ten wpis. Pominięto przygotowanie poprzedniego wydania i opisy buildera. Bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano obsługę wbudowanego dotyku XPT2046 w CYD v3 z wyświetlaczem ST7789 (`SUPLA_TFT_ILI9341`). Osobna magistrala dotyku korzysta z pary GPIO Touch MOSI i Touch SCK na klasycznym ESP32. Import i eksport szablonów zachowują oba przypisania. Ta magistrala jest niedostępna w kompilacjach z `SUPLA_LAN_W5500`.

### Poprawki

- Po wybraniu kontrolera ST7789 w ustawieniach wyświetlacza pojawia się sekcja konfiguracji TFT.
- W tekstach wyświetlacza znaki ² i ³ są zastępowane cyframi `2` i `3`.

## NX26.11.17.3

<!-- codex-changelog: fe40b91007f9bd2692ae2750fe661bbcc55ea520..d2954101315e2d832bab8f5738f7a3dca9bb1025 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.17.3. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicy kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Poprawiono inicjalizację wyświetlaczy TFT bez przypisanego GPIO RESET (`SUPLA_TFT_ILI9341`), w tym CYD v3. Nieprzypisany RESET nie blokuje już uruchomienia ekranu i sterowania podświetleniem. Przypisane piny nadal podlegają walidacji.

## NX26.11.17.2

<!-- codex-changelog: 896440d01184ea8011e6ced5d75115affac23fb6..fe40b91007f9bd2692ae2750fe661bbcc55ea520 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.17.2. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania oraz opisy buildera. Opis oparto na różnicach kodu projektu; w tym zadaniu bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano obsługę 16-pinowego ekspandera PCA9535 i zgodnych modułów przekaźnikowych XL9535 (`SUPLA_PCA9535`). W ustawieniach I/O Expanders dostępne są wybór magistrali I2C, adresy `0x20`–`0x27` oraz istniejące funkcje przekaźników, rolet, wyjść HVAC, przycisków i wejść binarnych, zależnie od włączonych funkcji firmware. Sterownik zapisuje nieaktywne stany przed włączeniem wyjść; nieużywane piny pozostają wejściami. Wejścia wymagają zewnętrznych rezystorów podciągających.
- Import konfiguracji ekspanderów przyjmuje nazwy `PCA9535` i `XL9535`, a eksport używa nazwy `PCA9535`. Obsługa korzysta z istniejącego zapisu konfiguracji i kopii zapasowych, bez nowych kluczy ani zmiany formatu danych.

## NX26.11.17.1

<!-- codex-changelog: d2d30e80041451e3c7ed519ad8185ae6af3bd7f6..896440d01184ea8011e6ced5d75115affac23fb6 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.17.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania oraz opisy buildera. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano wybór wyświetlacza TFT ST7789 dla ESP32-2432S028R CYD v3 w istniejących ustawieniach wyświetlacza (`SUPLA_TFT_ILI9341`). Sterownik obsługuje rozdzielczość 240×320, SPI w trybie 3 z częstotliwością 20 MHz, kolory BGR i wyłączoną inwersję. Kolejność kolorów jest zachowana również po zmianie orientacji podczas pracy. Wybór korzysta z istniejącego pola konfiguracji, bez nowych kluczy ani powiększania zapisu. Wbudowany dotyk CYD v3 na osobnej magistrali SPI pozostaje nieobsługiwany.

## NX26.11.16.1

<!-- codex-changelog: 2c7a1158acc783256dc8de4005aa1fdf95fc1825..d2d30e80041451e3c7ed519ad8185ae6af3bd7f6 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.16.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano baner dobrowolnego wsparcia rozwoju na stronie głównej i podstronach konfiguracji, z przyciskami BuyCoffee i PayPal oraz tekstami PL/EN. Przeglądarka aktualizuje adresy ze strony projektu, akceptując tylko linki HTTPS do tych serwisów. Przy braku dostępu do strony pozostają dostępne adresy zapasowe zapisane w firmware.

### Poprawki

- Strona główna wyświetla temperaturę i wilgotność z Linków bezpośrednich również w firmware bez obsługi lokalnych czujników temperatury i wilgotności (`SUPLA_DIRECT_LINKS`).

## NX26.11.15.1

<!-- codex-changelog: 21e1dfa767473402ac8fe6459e5bd06951aec59e..2c7a1158acc783256dc8de4005aa1fdf95fc1825 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.15.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania oraz pliki buildera i przykłady biblioteki bez wpływu na firmware. Opis oparto na różnicach kodu projektu i metadanych dołączonej biblioteki; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Dodano wybór wyświetlacza TFT ST7796/ST7796S przez SPI na ESP32 z obszarem obrazu 320×480 lub 480×320. Wykorzystuje istniejące widoki termostatu, konfigurację GPIO, jasność, przygaszanie i numerację stron. Powiększono bufory rysowania dla nowej rozdzielczości. Obsługa korzysta z dotychczasowej flagi `SUPLA_TFT_ILI9341` i dołączonej lokalnie biblioteki Adafruit ST7735 and ST7789 Library 1.12.0; dotyk pozostaje obsługiwany przez XPT2046 po SPI.

### Poprawki

- Menu ustawień OLED/TFT ma wspólną nazwę „Wyświetlacz”, a sekcje „Wyświetlacz / Ogólne” i „Wyświetlacz / Ekrany” korzystają z istniejących tłumaczeń PL/EN.
- Zmiana typu wyświetlacza oraz pierwszy zapis konfiguracji wyświetlają wspólną informację o wymaganym restarcie po udanym zapisie.
- Usunięto diagnostyczny wydruk na port szeregowy przy zmianie orientacji w dołączonym sterowniku ST7796S.

## NX26.11.14.1

<!-- codex-changelog: 334fe56ad9e99182f14eef02610df6289cd1b3e9..21e1dfa767473402ac8fe6459e5bd06951aec59e -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.14.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Uwzględniono zleconą aktualizację sterownika rolet w bibliotece SUPLA. Opis oparto na różnicach kodu; bez kompilacji, uruchamiania testów regresyjnych i testów na urządzeniu. -->

### Poprawki

- Poprawiono czas pracy rolet i żaluzji po komendach ruchu w górę lub w dół. Po osiągnięciu krańcowej pozycji i pochylenia odliczany jest tylko skonfigurowany margines czasu, również przy ponownym uruchomieniu ruchu na krańcu. Zachowano obsługę niepoprawnej konfiguracji pochylenia (`SUPLA_ROLLERSHUTTER`).

### Zmiany techniczne

- Zsynchronizowano plik źródłowy i nagłówek sterownika rolet z SUPLA main, dodając wspólną metodę sprawdzania gotowości wyjść `isOutputReady()`. Dodano sześć testów regresyjnych obejmujących marginesy ruchu, przyciski i pochylenie żaluzji.

## NX26.11.13.1

<!-- codex-changelog: a04404af1229da42fbef714a5a78d105c896c93d..334fe56ad9e99182f14eef02610df6289cd1b3e9 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.13.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Kanał temperatury z Linku bezpośredniego wyświetla na stronie głównej wartość w °C zamiast komunikatu „Nieobsługiwany typ kanału”, również w firmware bez obsługi lokalnych termometrów (`SUPLA_DIRECT_LINKS`).

## NX26.11.12.2

<!-- codex-changelog: 47dbc045cee3ad8d9497b49373112fab8c828948..a04404af1229da42fbef714a5a78d105c896c93d -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.12.2. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- TFT ILI9341 na ESP32 obsługuje przygaszanie po ustawionym czasie bezczynności. Jasność normalna i po bezczynności mają skalę 0–100%; jasność po bezczynności nie przekracza normalnej. Domyślne 0% wyłącza podświetlenie, a zerowy czas wyłącza limit bezczynności. Ustawienie przygaszania jest dostępne przy poprawnie przypisanym GPIO TFT BL (`SUPLA_TFT_ILI9341`).
- Opcjonalny numer strony w górnym pasku TFT, np. 2/5, uwzględnia kolejność przełączania, Show/Hide oraz Custom Screen. Numeracja jest domyślnie wyłączona i zapisywana razem z ustawieniami TFT; starsza konfiguracja zachowuje dotychczasowe zachowanie (`SUPLA_TFT_ILI9341`).

### Poprawki

- Pierwsze dotknięcie lub naciśnięcie przycisku po bezczynności TFT tylko przywraca normalną jasność. Odświeżanie danych i automatyczne przełączanie stron nie wybudzają podświetlenia.
- Usunięto nakładanie się tekstu w menu TFT w orientacji pionowej przez dopasowanie rozmiaru czcionki dłuższych pozycji.
- Linki bezpośrednie odczytują pole JSON `unit` dla pomiaru ogólnego i licznika impulsów. Jednostka jest wyświetlana obok wartości na OLED i TFT, także w widoku listy i na Custom Screen. Brak pola zachowuje dotychczasową jednostkę, a pusta wartość lub `null` ją usuwa (`SUPLA_DIRECT_LINKS`).

## NX26.11.12.1

<!-- codex-changelog: b7ab18f662ba45b8fa218016c32f3bab741d6151..47dbc045cee3ad8d9497b49373112fab8c828948 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.12.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Podstawowe zabezpieczenie wyjść obsługuje próg napięcia pierwszej fazy. Opcja „Wszystkie przekaźniki” wyłącza zarejestrowane wyjścia przekaźnikowe po przekroczeniu progu lub przy niepoprawnym pomiarze, a po spadku poniżej progu włącza je, również jeśli wcześniej były wyłączone (`SUPLA_OUTPUT_PROTECTION`).

### Poprawki

- Przy zmianie limitów temperatury HVAC nastawy programów harmonogramu są automatycznie dopasowywane do najbliższej granicy nowego zakresu. Uwzględniany jest także obsługiwany harmonogram alternatywny; tryby programów i przypisania czasowe pozostają bez zmian. Zachowano walidację konfiguracji i odstępu między temperaturami grzania i chłodzenia (`SUPLA_HVAC`).
- Skala termostatu na TFT korzysta z ustawionych limitów zamiast stałego zakresu 5–40°C. Etykiety i pozycje znaczników uwzględniają czujnik używany do sterowania, a zmiana granic odświeża widok (`SUPLA_TFT_ILI9341`, `SUPLA_HVAC`).
- Odrzucone nastawy HVAC pokazują w GUI przyczynę błędu limitów, konfiguracji lub harmonogramu. Wspólna obsługa zapisu rozróżnia odrzucenie nastaw od niepoprawnego formularza i wraca do strony ustawień bez zgłaszania sukcesu ani wykonywania zapisu.

## NX26.11.08.2

<!-- codex-changelog: 71952b47eea44aff22dee8697ec1908cd551a107..b7ab18f662ba45b8fa218016c32f3bab741d6151 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalna zmiana BUILD_VERSION do NX26.11.08.2. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na zmianach kodu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Linki bezpośrednie obsługują liczniki impulsów: przeliczoną wartość udostępniają jako kanał pomiaru ogólnego przeznaczenia SUPLA (`SUPLA_DIRECT_LINKS`).

### Poprawki

- Licznik jednofazowy w Linkach bezpośrednich odczytuje pierwszą fazę także wtedy, gdy odpowiedź zawiera kilka faz (`SUPLA_DIRECT_LINKS`).

## NX26.11.08.1

<!-- codex-changelog: 49f1dd95078c8408ccbb6ceb8ae96663a63102dd..71952b47eea44aff22dee8697ec1908cd551a107 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.11.08.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania i techniczne włączenie SUPLA_DIRECT_LINKS w domyślnych flagach. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Linki bezpośrednie obsługują pomiar ogólnego przeznaczenia: odczytują liczbowe pole `value`, także wartości ujemne, i udostępniają wynik jako kanał SUPLA (`SUPLA_DIRECT_LINKS`).

### Poprawki

- Na OLED-ach o szerokości do 64 pikseli wartość i jednostka mają osobne rozmiary czcionki. Zbyt szeroki odczyt korzysta z mniejszej czcionki, a długie nazwy są skracane wielokropkiem z zachowaniem miejsca na wskaźnik Wi-Fi (`SUPLA_OLED`).
- ADC akceptuje numery kanałów przydzielane przez wspólny mechanizm również poza zakresem 81–111, w tym kanał 79 używany przy ekspanderach. Zachowano sprawdzanie poprawności GPIO i konfliktów kanałów (`SUPLA_ADC`).
- Błędy na stronie WWW są wyświetlane przez 5 sekund zamiast 2,5 sekundy. Kolejne komunikaty w kolejce uwzględniają wydłużony czas błędu.
- Kopia zapasowa uwzględnia parametry kanałów pomiaru ogólnego przeznaczenia tworzonych przez Linki bezpośrednie, w tym jednostkę, precyzję i skalowanie (`SUPLA_DIRECT_LINKS`).

### Konfiguracja

- Ustawienia ADC Pin przeniesiono z parametrów I/O na osobną stronę `/adc`, dostępną przyciskiem na stronie głównej. Odnośniki przy GPIO prowadzą do właściwego wejścia, a odczyty i pobieranie punktów kalibracji korzystają z nowej strony (`SUPLA_ADC`).
- Skrócono polską nazwę kafla „Linki bezpośrednie” do „Linki”.

## NX26.11.07.1

<!-- codex-changelog: 524a5665695e662e99b8e5aa680263b9b86c8ac4..49f1dd95078c8408ccbb6ceb8ae96663a63102dd -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.11.07.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania oraz opisane już w nim grupowanie pinów ekspanderów i zmianę kolejności pól konfiguracji. Opis uwzględnia końcowy stan kodu, bez cofniętego trybu pary roleta/przekaźniki. Bez kompilacji i testów na urządzeniu. -->

### Poprawki

- Na OLED oba wyjścia rolety mają osobne pola. Ich podświetlenie pokazuje stan pinów wyjściowych zamiast pozycji rolety, więc zamknięta roleta nie jest stale oznaczona jako włączony przekaźnik. Liczba stron uwzględnia oba kierunki na GPIO i ekspanderach (`SUPLA_OLED`, `SUPLA_ROLLERSHUTTER`).
- Ujednolicono numery wyjść ekspanderów w etykietach OUT i na OLED: odpowiadają kolejności przypisanych kanałów SUPLA, a dla rolety kierunek góra poprzedza dół. Oba wyjścia mają osobne oznaczenia niezależnie od numerów fizycznych pinów (`SUPLA_IO_EXPANDER`).
- Numery wejść ekspanderów na OLED odpowiadają kolejnym etykietom IN zamiast grupom sterowania. Przyciski góra/dół należące do tej samej grupy mają osobne pola; wejścia binarne korzystają z tej samej numeracji (`SUPLA_OLED`, `SUPLA_IO_EXPANDER`).
- Poprawiono kontrolę zajętości kanału przed uruchomieniem rolety. Przy zapisie i imporcie konfiguracji ekspanderów sprawdzana jest również dostępność kolejnego numeru zarezerwowanego dla pary wyjść.

### Zmiany techniczne

- Rolety na GPIO i ekspanderach korzystają z jednego kanału SUPLA. Usunięto tryb przełączania pary na dwa niezależne przekaźniki (`SUPLA_ROLLERSHUTTER`).

## NX26.11.06.1

<!-- codex-changelog: 4ea7e06d9351aa52261880aeaed4ed6ce0d3b206..524a5665695e662e99b8e5aa680263b9b86c8ac4 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz wszystkie lokalne zmiany wydania: BUILD_VERSION, obsługa par roleta/przekaźniki, rezerwacja kanałów, konfiguracja ekspanderów i dokumentacja. Lokalne zmiany i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Nowe funkcje

- Grupy silników rolet na GPIO i ekspanderach korzystają z pary dwóch kolejnych kanałów SUPLA. Domyślnie pierwszy obsługuje roletę, a drugi jest niedostępny; zmiana funkcji pierwszego na przekaźnik udostępnia dwa niezależne przekaźniki. Powiązania przycisków i kanałów Action Trigger są aktualizowane przez bibliotekę przy zmianie trybu (`SUPLA_ROLLERSHUTTER`).

### Poprawki

- Siatka wyjść OLED uwzględnia oba kanały pary roletowej podczas rysowania pól i obliczania liczby stron. Drugi kanał nie znika z widoku (`SUPLA_OLED`).
- Przydział, walidacja i import konfiguracji rezerwują oba kanały każdej pary roletowej. Konflikt zajętego drugiego kanału blokuje uruchomienie pary zamiast zmieniać numery innych kanałów.
- Poprawiono domyślne nazwy kanałów ekspanderów: para roletowa wskazuje numery obu wyjść, przyciski otrzymują kolejne numery wejść, a wejścia binarne uwzględniają przypisaną grupę (`SUPLA_IO_EXPANDER`).

### Konfiguracja

- Widok pinów ekspanderów posortowanych według grup pokazuje zwijane sekcje z liczbą pinów. Zachowuje rozwinięte grupy i aktywne pole podczas ponownego sortowania; pole grupy znajduje się przed wyborem funkcji (`SUPLA_IO_EXPANDER`).

## NX26.11.05.1

<!-- codex-changelog: a147c94b09fe8f0b7d17aaa6f2c5c173bc0ba34b..4ea7e06d9351aa52261880aeaed4ed6ce0d3b206 -->
<!-- Zakres od końcowego hasha ostatniego opisanego wydania do HEAD oraz lokalne podbicie BUILD_VERSION do NX26.11.05.1. Lokalna zmiana wersji i ten wpis nie są zawarte w hashu końcowym. Pominięto przygotowanie poprzedniego wydania, pliki skilli, dokumentację jako osobne punkty, odłożony patch ConfiguredRollerShutter oraz wewnętrzne zmiany biblioteki supla-device. Opis oparto na różnicach kodu projektu; bez kompilacji i testów na urządzeniu. -->

### Poprawki

- W konfiguracji ekspanderów zachowano pozycję przewijania podczas sortowania pinów według grupy. Zapis bez zmian pomija ponowną walidację i zapisywanie konfiguracji.
- Poprawiono rezerwowanie już przypisanych kanałów ekspanderów oraz ponowny przydział kanału po zmianie grupy przekaźnika lub wejścia binarnego.
- Domyślne nazwy kanałów ekspanderów zawierają numer ekspandera i pinu. Przyciski mają prefiks `IN`, przekaźniki `OUT`, a nazwy rolet wskazują piny obu kierunków; przyciski rolet otrzymują oznaczenie kierunku (`SUPLA_IO_EXPANDER`).
- Zmniejszono wysokość wierszy tabeli odczytów na stronie głównej i dopasowano szerokość kolumn. Numer kanału oraz jego nazwa są wyświetlane w osobnych wierszach.
- Usunięto zagnieżdżenie gotowych sekcji ustawień w dodatkowej sekcji parametrów I/O.
- Na OLED poprawiono rozmieszczenie informacji o sieci, wskaźników statusu i siatki kanałów. Ekran sieci oraz siatki wejść i wyjść są tworzone niezależnie od ustawienia widoku przeglądowego (`SUPLA_OLED`).
- Zapis zmian typu OLED, jasności, ukrytych ekranów lub widoku kanałów sygnalizuje konieczność restartu przez wspólny komunikat, po udanym zapisie (`SUPLA_OLED`).

### Konfiguracja

- JSON ekspanderów eksportuje czytelne ustawienia zamiast liczbowego `flags`, w tym `startup`: `restore`, `off` lub `on` dla przekaźników i PWM. Import nie przyjmuje już pola `flags`; wymaga `active_level`, a dla przekaźników i PWM także `startup`.
- Eksport ekspanderów pomija numery kanałów SUPLA i liczniki ich przydziału. Import przydziela brakujące kanały według importowanej konfiguracji, bez zachowywania historii przydziału i dotychczasowej kolejności pinów.
- Usunięto osobne ustawienie trybu fizycznych przycisków rolet z parametrów I/O. Sterowanie korzysta z powiązań `attach()` biblioteki SUPLA (`SUPLA_ROLLERSHUTTER`).

### Zmiany techniczne

- Projekt korzysta z transportów MQTT udostępnianych przez supla-device zamiast ich lokalnych kopii (`SUPLA_MQTT`).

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
