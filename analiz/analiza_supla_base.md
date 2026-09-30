# Analiza numeracji `SuplaBase`

## Cel i zakres

Ocena wartości `SuplaBase` względem limitu protokołu, rzeczywistych alokatorów GPIO/I²C/ekspanderów/Zigbee oraz trwałości numerów kanałów. Analiza kodu na 30.09.2026; bez zmian implementacji. Domyślne parametry procedury: WEWNETRZNY_COT, INTERAKTYWNY, CAVEMAN_LOW_TOKEN.

## Najważniejsze ustalenia

`SuplaBase` jest **początkowym numerem kanału SUPLA**, używanym też jako kategoria funkcji w tabeli GPIO. Nie jest identyfikatorem typu protokołu. Protokół i biblioteka dopuszczają 128 numerów `0..127` (`lib/supla-device/src/supla-common/proto.h:372`, `supla/channels/channel.cpp:118`). Samo `MAX_CHANNELS` w projekcie oznacza maksymalną liczbę wpisów GPIO konfiguracji: 16 na ESP8266, 32 na ESP32; nie ogranicza protokołu do tylu numerów (`device_types.h:164-173`).

W projekcie nie ma jednego spójnego znaczenia „zakresu”. `findLowestFreeSuplaChannel(base)` przeszukuje **16 kolejnych numerów** od `base` bez granicy następnej wartości enum (`device_config.cpp:140-161`). `assignGroupedSuplaChannel` wyznacza `base + group - 1` i nie sprawdza zajętości przez wszystkie inne kategorie (`device_config.cpp:163-198`). Zigbee stosuje natomiast twarde granice z enum (`zigbee_bridge.cpp:313-351`). Tabela poniżej pokazuje nominalną partycję wyznaczoną przez kolejne wartości enum, **nie jednolity, egzekwowany przez projekt przydział**.

| Baza | Początek | Następna | Nominalne ID (liczba) | Aktywne wykorzystanie i faktyczny limit |
|---|---:|---:|---|---|
| RELAY | 0 | 16 | 0–15 (16) | GPIO/ekspander; ogólny alokator 0–15. Osobny limit obiektów przekaźników: 8 ESP8266 / 16 ESP32. |
| BUTTON | 16 | 32 | 16–31 (16) | GPIO/ekspander; Zigbee ActionTrigger 16–31. `MAX_BUTTON_CHANNELS` to 8 / 64, ale 64 nie oznacza 64 bezpiecznych ID w tej partycji. Drabinka rezystorowa może wygenerować kolejne ID poza nią. |
| LED | 32 | 36 | 32–35 (4) | LED/status LED GPIO. Alokator może przejść aż do 47. |
| ROLLER_SHUTTER | 36 | 40 | 36–39 (4) | Wyjście rolety z dwóch pinów/grupy; alokator może przejść do 51. |
| THERMOSTAT | 40 | 45 | 40–44 (5) | HVAC GPIO; limit obiektów HVAC 2 / 4. Alokator może przejść do 55. |
| ELECTRICITY_METER | 45 | 48 | 45–47 (3) | PZEM/HLW8012/CSE7766; alokator może przejść do 60. Piny UART/CF dla jednego miernika mogą dzielić numer. |
| THERMOMETER | 48 | 50 | 48–49 (2) | **Brak użycia poza deklaracją enum**. Nie stanowi rzeczywistej rezerwacji. |
| TEMP | 50 | 55 | 50–54 (5) | Zigbee termometr: dokładnie 5. GPIO nie mapuje obecnie funkcji na tę bazę. |
| TEMP_HUMID | 55 | 60 | 55–59 (5) | DHT22 i Zigbee termohigrometr lub higrometr; Zigbee łącznie ma tylko 5 ID w tej przestrzeni. Alokator DHT może przejść do 70. |
| TEMP_PRESS | 60 | 65 | 60–64 (5) | I²C BMP180/BMP280: zwykle **dwa kolejne kanały** (temperatura i ciśnienie). Alokator może znaleźć parę do 75/76. |
| TEMP_HUMID_PRESS | 65 | 70 | 65–69 (5) | I²C BME280: w kodzie dwa kolejne kanały. Alokator może przejść do 80/81. |
| DS18X20 | 70 | 80 | 70–79 (10) | GPIO DS18B20; alokator może przejść do 85. Jeden fizyczny pin może obsługiwać więcej niż jeden kanał czujników. |
| KPOP | 80 | 90 | 80–89 (10) | I²C BH1750 oraz Zigbee illuminance; Zigbee ma dokładnie 10 ID. |
| RGB | 90 | 95 | 90–94 (5) | Brak niezależnego użytkownika bazy; służy jako koniec zakresu KPOP w Zigbee. |
| RGBW | 95 | 100 | 95–99 (5) | RGB/CCT GPIO i PWM ekspandera; alokator może przejść do 110. |
| DIMMER | 100 | 105 | 100–104 (5) | Brak użytkownika bazy poza enum. |
| CCT | 105 | 110 | 105–109 (5) | Brak samodzielnej bazy: piny CCT są mapowane na RGBW. |
| BINARY_SENSOR | 110 | 124 | 110–123 (14) | GPIO/ekspander i Zigbee motion; Zigbee dokładnie 14. Alokator ogólny może przejść do 125. |
| UNSUPPORTED | 124 | 128 | 124–127 (4) | Znacznik końca zakresu Zigbee motion; ogólny alokator binarny może użyć 124–125. `126–127` nie ma bazy startowej. |

Suma nominalnych partycji to 128 ID. **Nie da się uczciwie podać jednej liczby „zmarnowanych” ID**: alokator ogólny może wejść w nominalnie pustą partycję, więc puste kategorie nie są twardo wyłączone. Gdyby traktować wyłącznie wartości enum jako sztywne przedziały, nieużywane bezpośrednio `THERMOMETER`, `RGB`, `DIMMER`, `CCT` to 17 ID, a końcowe cztery ID są niezadeklarowanym obszarem; część jest jednak dostępna dla sąsiadów przez okna 16 lub używana jako granica. To potencjał fragmentacji, nie dowód na 21 zawsze straconych kanałów.

## Duplikacje i różne znaczenia

- `THERMOMETER` jest martwą bazą, podczas gdy Zigbee termometr używa `TEMP`. Typy `TEMP`, `TEMP_HUMID`, `TEMP_PRESS`, `TEMP_HUMID_PRESS`, `DS18X20` rozróżniają obecny sposób tworzenia kanałów i urządzenia, lecz sama temperatura jest wspólną zdolnością; ciśnienie wymaga dodatkowego kanału, więc zakresy nie są zamienne bez kontroli liczby zajętych ID.
- `RGB`, `DIMMER`, `CCT` nie mają własnych alokacji. `RGBW` obsługuje faktyczne RGB i CCT. Nie należy jednak scalać obiektów wyjścia wyłącznie na podstawie podobnej nazwy; kod rozpoznaje grupę i typ pinu.
- Przekaźnik, roleta i HVAC mają inne elementy i funkcje SUPLA; wspólna pula ID jest możliwa, ale typy nie są semantycznie duplikatami.
- Przycisk tworzy ActionTrigger, a czujnik binarny kanał binarny. Nie należy ich utożsamiać; współdzielić można wyłącznie sposób przydziału wolnego numeru.

## Ryzyka i przykłady

1. **Wyciekanie między partycjami:** piąty LED może otrzymać numer 36, nominalnie początek rolet. W kolejności odwrotnej grupa rolety może dostać ten sam numer, bo `assignGroupedSuplaChannel` nie ma pełnego testu zajętości dla kandydata. Przy starcie `Channel::setChannelNumber` może wtedy przestawić kolidujący kanał (`channel.cpp:118-132`).
2. **Za wąskie zakresy Zigbee:** szósty termometr Zigbee lub szósty termohigrometr/higrometr jest odrzucony mimo wielu wolnych ID w protokole; 15. czujnik ruchu Zigbee również. Każdy czujnik ruchu + światła zużywa ponadto jeden z 10 ID KPOP. Limit rekordów Zigbee wynosi 16 (`zigbee_bridge.cpp:54`).
3. **Nierówne realne granice:** 20 przekaźników nie uzyska 20 kanałów przez ogólny alokator `0..15`; na ESP32 dodatkowo mapa przekaźników ma limit 16, na ESP8266 8. Dla 20 przycisków ogólny alokator `16..31` również się kończy, choć mapa przycisków ESP32 ma pojemność 64. Kilka wyjść RGBW (nominalnie 5) może wyjść do obszaru DIMMER/CCT. Kombinacja takich konfiguracji może dać konflikt, nawet jeśli globalnie nie zbliża się do 128 kanałów.
4. **Niepełna kontrola konfliktów:** `isSuplaChannelConfigured` patrzy na GPIO, I²C i wybrane ekspandery, nie na zapisane rekordy Zigbee. Zigbee przy tworzeniu kanałów sprawdza bieżące elementy i konfigurację, lecz kolejność tworzenia nadal ma znaczenie. Wielokanałowy I²C i Zigbee motion + lux potrzebują atomowej rezerwacji obu numerów.
5. **Drabinka przycisków:** przy tworzeniu wielu ActionTrigger kod inkrementuje numer `uint8_t` w poszukiwaniu wolnego w mapie przycisków i nie ogranicza go do 31 ani bezpośrednio do 127 (`channel_manager.cpp:162-178`). Wymaga osobnej kontroli przy zmianie alokacji.

## Warianty docelowe

**A. Poprawione sztywne zakresy.** Można przydzielić większe przedziały przyciskom i sensorom Zigbee kosztem martwych baz. To łatwa poprawka lokalna, lecz przy 128 ID nie ma podziału, który jednocześnie zapewni 20 przekaźników, 20 przycisków i dużo kanałów wszystkich typów bez niewykorzystanych miejsc w innej kategorii.

**B. Kompaktowe zakresy.** Usunąć nieużywane kotwice `THERMOMETER/RGB/DIMMER/CCT`, złączyć zgodne grupy pomiarowe i przesunąć następne bazy. Zmniejsza fragmentację, ale nadal ogranicza liczby urządzeń na kategorię; zmiana istniejących numerów byłaby niezgodna z zapisanymi konfiguracjami i przypisaniem kanałów SUPLA Cloud.

**C. Dynamiczna pula.** Zachować typ kanału w `ChannelConfig`/rekordzie Zigbee, a numery `0..127` przydzielać z jednego rejestru zajętości. Algorytm `allocate(width, preferred)` powinien najpierw utrzymać zapisany poprawny numer, potem znaleźć pierwsze wolne miejsce; dla dwóch kanałów rezerwować parę atomowo. Numer zapisuje się trwale raz, **nie wylicza od nowa przy każdym starcie**, więc kolejność inicjalizacji nie zmienia numeracji. Pełna pula 128 bitów kosztuje 16 B RAM plus niewielki kod. Nie znosi limitów liczby fizycznych GPIO, wpisów konfiguracji ani rekordów Zigbee.

**D. Hybryda (rekomendacja).** Na początek zachować istniejące przydzielone numery, a `BASE_*` traktować jedynie jako preferowany start nowej alokacji. Jeden centralny alokator sprawdza wszystkie źródła, kompletne szerokości kanałów i globalny limit `0..127`; po wyczerpaniu obszaru preferowanego może użyć dowolnych wolnych ID. Typ funkcji pozostaje osobnym polem. To umożliwia wiele urządzeń jednego typu bez renumeracji starych kanałów. W nowej, nieprodukcyjnej instalacji Zigbee można zrezygnować z migracji rekordów eksperymentalnych, ale konfiguracja GPIO i identyfikacja kanałów po stronie SUPLA nadal wymagają decyzji przed renumeracją.

## Zalecane etapy i weryfikacja

1. Ustalić dla każdego producenta kanału szerokość rezerwacji oraz to, czy numer ma być współdzielony przez grupę (PWM, roleta). Kryterium: tabela faktycznie tworzonych kanałów dla konfiguracji GPIO/I²C/ekspandera/Zigbee bez duplikatów.
2. Dodać wspólny rejestr zajętości i przydział `preferred + fallback`, z odczytem zapisanych numerów przed przydziałem nowych. Kryterium: numer istniejącego kanału jest stały po restarcie, nie ma konfliktów, para kanałów jest rezerwowana razem.
3. Przepiąć kolejno alokatory GPIO, I²C, ekspanderów i Zigbee; usunąć regułę „16 od base” i walidować także ręcznie/grupowo wyliczone numery. Kryterium: konfiguracje przekraczające dawne partycje działają aż do rzeczywistych limitów obiektów lub 128 kanałów, a błąd braku miejsca jest jednoznaczny.

Ryzyko wdrożenia: średnie/wysokie, bo identyfikatory kanałów są utrwalone także w SUPLA Cloud. Plan wycofania przed zmianą produkcyjnej numeracji: kopia konfiguracji oraz zachowanie poprzedniego przydziału; dla obecnego eksperymentalnego Zigbee migracja może być pominięta po świadomym resecie. Nie zmieniać samego enum jako pierwszego kroku.
