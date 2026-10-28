---
name: dodaj-czujnik-i2c
description: Dodaj obsługę nowego czujnika I2C do GUI-Generic-NX, z wykrywaniem magistrali i adresu, sterownikiem SUPLA, importem JSON opartym na szablonach Tasmota oraz wpisem w builder.yaml. Użyj przy rozszerzaniu istniejącej listy czujników I2C, nie przy dodawaniu ekspanderów GPIO.
---

<!-- SPDX-FileCopyrightText: 2026 krycha88 -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Dodawanie czujnika I2C

Pracuj w repozytorium GUI-Generic-NX i przestrzegaj jego `AGENTS.md`.
Dodaj tylko zamówiony czujnik lub rodzinę. Jeśli nazwa obejmuje różne protokoły,
ustal rodzinę przed implementacją; nie dodawaj automatycznie wszystkich modeli.

## Wybór istniejącej ścieżki

- Wyszukaj dokładną nazwę czujnika i flagę. Sprawdź istniejący wrapper w
  `lib/supla-device/src/supla/sensor/` i najbliższy odpowiednik projektowy w
  `src/src/sensor/`; nie przeglądaj całej biblioteki.
- Odczytaj właściwe fragmenty `I2CSensorDesc`, `detectI2CSensor()`,
  `ChannelManager::initI2C()` i deklaracje alokacji w
  `src/src/device/device_config.h`. Nie twórz równoległego mechanizmu.
- Adresy, polecenia identyfikacji, CRC i czas pomiaru potwierdź w dokumentacji
  producenta lub kodzie utrzymywanej biblioteki. ACK potwierdza obecność adresu,
  a nie model. Jeśli brak bezpiecznej identyfikacji, opisz ograniczenie.

## Flagi i deskryptor

1. Sprawdź wzorzec flag w `platformio.ini`. Dla niezależnego czujnika dodaj
   `SUPLA_<MODEL>`; rozszerzenie istniejącego czujnika używa jego flagi.
   Nie włączaj nowej opcji domyślnie bez polecenia.
2. W `src/src/device/device_types.h` dopisz `I2CSensorType` na końcu enum,
   bez zmiany wcześniejszych wartości zapisanych w konfiguracji.
3. Podłącz flagę do istniejących zdolności I2C. Dla czujnika temperatury
   i wilgotności rozszerz `SUPLA_I2C_THERM_HYGRO`, używane także przez
   `SUPLA_I2C_SENSOR_UI`. Dla innego rodzaju sprawdź właściwą istniejącą
   zdolność i warunek prezentacji kanału. Nie dopisuj kolejnego modelu do
   listy w `custom_html_generator.cpp`, jeśli wystarcza wspólna flaga.
4. W `src/src/sensor/i2c_sensor_parameter.cpp` dodaj jeden wpis
   `i2cSensorList[]` pod flagą czujnika: typ, domyślny adres, etykieta,
   bazy kanałów, `/* alternateAddress */`, `/* chipIdD0 */`, `/* detect */`.
   Nie rezerwuj kanału wtórnego, jeśli czujnik go nie potrzebuje.

## Proste wykrywanie

- Adres alternatywny deklaruj w tabeli; `0` oznacza brak.
- Gdy identyfikator jest jednobajtowy w rejestrze `0xD0`, wpisz go w
  `chipIdD0`, a `detect` ustaw na `nullptr`. Zachowaj wspólny odczyt:
  nie zastępuj wartości ID szablonami, lambdami ani osobnymi funkcjami modeli.
- Gdy protokół jest inny, ustaw `chipIdD0` na `0` i wskaż prostą funkcję
  `bool(TwoWire *, uint8_t)` w polu `detect`. Przykład: `SHT3x::detect`
  odczytuje status poleceniem `0xF32D` i sprawdza CRC. Utrzymuj protokół
  w sterowniku i współdziel jego potrzebne operacje zamiast powielać CRC.
- Jeśli wystarcza potwierdzenie adresu i nie ma bezpieczniejszej identyfikacji,
  użyj `chipIdD0 = 0` i `detect = nullptr` z opisanym ograniczeniem.
- Nie dodawaj warunków `desc.type == ...` ani switcha modeli we wspólnej
  pętli wykrywania. Nie zmieniaj działających deskryptorów innych czujników.
- Użyj `detectI2CSensor()`: I2C 1 przed I2C 2, tylko zadeklarowane adresy.
  Zachowaj model jednego skonfigurowanego urządzenia danego typu.

## Sterownik i kanały

- Korzystaj z odpowiedniej klasy SUPLA, np. `ThermHygroMeter`. Jeśli istniejący
  wrapper wymaga zmian, umieść wersję projektową w `src/src/sensor/<model>.h`;
  nie edytuj biblioteki zewnętrznej. Zachowaj jej autorów i licencję przy kopiowaniu.
- Przyjmuj wykryte `TwoWire *` i adres. Inicjalizacja, pomiary i każda próba
  odzyskania muszą używać tej samej pary; bez powrotu do domyślnego `Wire`.
- Harmonogram oprzyj na `millis()`. Nie dodawaj `delay()` ani aktywnego czekania.
  Sprawdź także, czy użyta metoda biblioteki nie blokuje oczekiwaniem na pomiar.
  Jeden cykl powinien dostarczać spójne wartości wszystkich pomiarów.
- Reużyj odstęp odczytów klasy bazowej, ale sprawdzaj termin tylko raz:
  nie powtarzaj harmonogramu przez wywołanie jej `iterateAlways()` po własnym
  sprawdzeniu. Obsłuż błędy bez publikowania niezweryfikowanych danych.
- Nagłówek dodaj pod flagą w `channel_manager_config.h`; jeśli deskryptor
  wskazuje metodę klasy, jego plik także potrzebuje odpowiedniego include.
  To niezależne jednostki kompilacji, nie powód do nowej warstwy pośredniej.
- Dodaj konstrukcję w `initI2C()` po istniejącej detekcji i walidacji kanałów.
  Użyj zapisanych numerów; nie przydzielaj ich ponownie na starcie.
- Zapis pozostaw w istniejącej ścieżce I2C korzystającej z
  `findFreeSensorChannel()`. Nie dodawaj własnych checkerów kolizji.
  Sprawdź `findFirstThermometerChannel()`, gdy nowy czujnik mierzy temperaturę.

## Konfiguracja, builder i dokumentacja

- Korzystaj z istniejącego `I2CSensorConfig` i formularza I2C Sensors.
  GPIO pochodzą z GPIO Functions; wykryta magistrala i adres pozostają w RAM.
  Do prezentacji lokalizacji używaj `getI2CSensorLocation()`.
- Przed nowym zapisem trwałym oceń liczbę kluczy, rozmiar i RAM ESP8266.
  Preferuj istniejący rekord zamiast nowych pól lub blobów. Nowe ścieżki
  poza `/supla-dev.cfg` wymagają eksportu i importu backupu.
- Dodaj opcję PL/EN w sekcji I2C `builder.yaml` i podbij jego `version`
  zgodnie z komentarzem w pliku. Opis ma zgadzać się z zakresem sterownika.
- W `UserManual.md` opisz flagę, modele, adresy, ograniczenia identyfikacji,
  zachowanie po błędzie i konieczność restartu po zmianie lokalizacji.
  Zwykły zapis ustawień używa wspólnego `WebMessage::requireRestart()`.
- Nie podbijaj `BUILD_VERSION`, nie generuj wydania ani commita bez zlecenia.

## Import JSON oparty na Tasmota

- Dodanie czujnika obejmuje również obsługę jego konfiguracji w istniejącym
  imporcie JSON opartym na szablonach Tasmota. Sprawdź właściwe funkcje w
  `src/src/template/template_board.cpp` oraz identyfikatory w
  `src/src/template/tasmota_functions.h`.
- Najpierw sprawdź import, eksport i mapowanie odwrotne dla nowego typu
  czujnika oraz przypisania I2C SDA/SCL i numeru magistrali. Jeśli ścieżki
  już istnieją i są symetryczne, pozostaw je bez zmian i wskaż to w wyniku.
- Uzupełnij tylko brakującą obsługę, zgodnie z istniejącym formatem rozszerzeń
  projektu i pod flagą czujnika. Zachowaj istniejące identyfikatory i zgodność
  wcześniejszych JSON-ów. Reużyj konfiguracji I2C i wspólnej alokacji kanałów;
  nie zapisuj wykrytego adresu ani magistrali jako nowej konfiguracji.
- Nie wnioskuj o modelu czujnika wyłącznie z GPIO SDA/SCL: szablon Tasmota
  może określać tylko magistralę. Jeśli potrzebne jest jawne wskazanie typu,
  użyj rozszerzenia `I2C_SENSORS` projektu: tablica rekordów
  `["SHT4X",1,40]` oznacza typ, włączenie (0/1) i kanał SUPLA.
  Rozszerz istniejący parser i eksporter o zamówiony typ; dla czujników
  wymagających drugiego kanału zachowaj go jawnie w formacie. Jeśli wymagane
  rozszerzenie jeszcze nie istnieje, dodaj import i eksport razem, z walidacją
  przed zmianą konfiguracji. Nie wymyślaj identyfikatorów
  Tasmota; nowe oficjalne identyfikatory potwierdź w źródłach Tasmota.
- Sprawdź import przykładowego JSON-a z nowym czujnikiem oraz cykl
  eksport → import: typ, włączenie, kanały i przypisania GPIO muszą zostać
  zachowane. Uwzględnij wyłączoną flagę i nieobsługiwany typ zgodnie z
  dotychczasowym zachowaniem importera. Nie dodawaj pliku przykładu ani testu,
  jeśli wystarczy lokalna weryfikacja istniejącej ścieżki.

## Walidacja i zakończenie

Sprawdź diff i składnię zmienionej konfiguracji dostępnymi lokalnie narzędziami.
Przejdź ścieżki: oba obsługiwane adresy, każda magistrala, brak czujnika,
błąd CRC/odczytu, odzyskanie i wyłączona flaga. Oddziel analizę kodu od
rzeczywistych testów sprzętowych. Nie instaluj narzędzi w celu walidacji.
Kompiluj tylko po jawnym żądaniu wskazującym środowisko, zgodnie z `AGENTS.md`.

Podaj zmienione pliki, dokładne komendy walidacji i wyniki oraz ograniczenia.
Jeśli dodano konfigurację trwałą, raportuj koszt kluczy, rozmiaru i RAM;
jeśli wykorzystano istniejącą strukturę bez powiększania, wskaż to wprost.
