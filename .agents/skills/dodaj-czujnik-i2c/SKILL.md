---
name: dodaj-czujnik-i2c
description: Dodaj czujnik pomiarowy I2C lub rozszerz zakres jego adresów w GUI-Generic-NX. Wykorzystaj wspólny wybór wielu urządzeń, kanały SUPLA, szablony JSON i builder.yaml. Ekspandery GPIO, OLED, RTC i FRAM mają własne ścieżki.
---

<!-- SPDX-FileCopyrightText: 2026 krycha88 -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Dodawanie czujnika I2C

Pracuj w repozytorium GUI-Generic-NX i przestrzegaj jego `AGENTS.md`.
Dodaj tylko zamówiony czujnik lub rodzinę. Jeśli nazwa obejmuje różne protokoły,
ustal rodzinę przed implementacją.

**Jeden model ma jeden typ, jeden deskryptor i jeden sterownik.** Każda wybrana
para magistrala–adres otrzymuje własną instancję sterownika i kanały SUPLA.
Jeśli użytkownik chce podłączyć kolejny egzemplarz obsługiwanego modelu,
najpierw sprawdź jego adresy i dostępne magistrale. Gdy obecna obsługa wystarcza,
podaj ustawienia GPIO i kroki wyboru w GUI. Nie dodawaj typu z sufiksem `_2`,
osobnej flagi, klasy, formularza ani ścieżki zapisu dla drugiej sztuki.

## Wybór istniejącej ścieżki

- Wyszukaj dokładną nazwę czujnika i flagę. Sprawdź istniejący wrapper w
  `lib/supla-device/src/supla/sensor/` i najbliższy odpowiednik projektowy w
  `src/src/sensor/`; nie przeglądaj całej biblioteki.
- Sprawdź `I2CSensorDesc` i `i2cSensorList[]` w `src/src/sensor/i2c_sensor_parameter.{h,cpp}`,
  `ChannelManager::initI2C()` w `src/src/device/channel_manager.cpp` i deklaracje
  alokacji w `src/src/device/device_config.h`. Wybierz najbliższy wzorzec
  według adresowania, sposobu identyfikacji i liczby kanałów.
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
4. W `i2cSensorList[]` pod flagą czujnika podaj typ, adres podstawowy,
   etykietę, `base`, `secondaryBase`, `/* alternateAddress */`,
   `/* chipIdD0 */`, `/* detect */` i opcjonalnie `/* lastAddress */`.
   Dobierz bazy do kanałów SUPLA. SHT4x używa jednego kanału temperatury
   i wilgotności (`BASE_TEMP_HUMID`, `BASE_NONE`). BME280 ma też kanał
   ciśnienia (`BASE_TEMP_HUMID`, `BASE_PRESSURE`).

## Adresy i wykrywanie

| Adresowanie | Pola deskryptora | Wzorzec |
| --- | --- | --- |
| Jeden adres | `address`, `alternateAddress = 0` | AHT10 |
| Dwa adresy | `address` i `alternateAddress` | SHT4x, BH1750 |
| Kolejne adresy | `address`, `alternateAddress = 0`, `lastAddress` włącznie | TMP102, LM75 |

`I2CSensorDesc::location()` i `slotFor()` przeliczają pozycję na magistralę
i adres w obu kierunkach. Zachowaj kolejność istniejących adresów, ponieważ
zapisana pozycja musi po aktualizacji wskazywać tę samą sondę. Zakres mieści
do 8 adresów na magistralę. Jeśli model wymaga więcej adresów lub innego
układu, ustal zakres rozszerzenia przed zmianą wspólnego formatu.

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
- `detectI2CSensor()` sprawdza adresy z deskryptora. Tryb automatyczny
  szuka najpierw na I2C 1, potem na I2C 2 przy `SUPLA_SECOND_I2C`.
  Wybór konkretnej lokalizacji ogranicza odczyty do tej pary. Dwa urządzenia
  o identycznym adresie wymagają oddzielnych magistral. ESP8266 ma w NX
  jedną magistralę. Ponownie wykorzystaj `isI2CLocationInUse()` do ochrony
  przed przypisaniem tej samej pary dwóm sterownikom.

## Sterownik i kanały

- Korzystaj z odpowiedniej klasy SUPLA, np. `ThermHygroMeter`. Jeśli istniejący
  wrapper wymaga zmian, umieść wersję projektową w `src/src/sensor/<model>.h`;
  nie edytuj biblioteki zewnętrznej. Zachowaj jej autorów i licencję przy kopiowaniu.
- Przekaż do sterownika `wire` z `getI2CSensorBus()` oraz `location.address`,
  gdy sterownik obsługuje wybór adresu. Sprawdź, czy biblioteka pozwala
  uruchomić kilka instancji równocześnie. Obiekt biblioteki, wyniki, stan
  pomiaru i czas odczytu trzymaj w instancji. Przy inicjalizacji, pomiarach
  i ponownych próbach używaj tej samej pary magistrala–adres.
- Harmonogram oprzyj na `millis()`. Nie dodawaj `delay()` ani aktywnego czekania.
  Sprawdź także, czy użyta metoda biblioteki nie blokuje oczekiwaniem na pomiar.
  Jeden cykl powinien dostarczać spójne wartości wszystkich pomiarów.
- Reużyj odstęp odczytów klasy bazowej, ale sprawdzaj termin tylko raz:
  nie powtarzaj harmonogramu przez wywołanie jej `iterateAlways()` po własnym
  sprawdzeniu. Obsłuż błędy bez publikowania niezweryfikowanych danych.
- Nagłówek dodaj pod flagą w `channel_manager_config.h`; jeśli deskryptor
  wskazuje metodę klasy, jego plik także potrzebuje odpowiedniego include.
  To niezależne jednostki kompilacji, nie powód do nowej warstwy pośredniej.
- Dodaj jeden `case` w `initI2C()` po wspólnej walidacji kanałów i wyborze
  magistrali. Pętla już przechodzi po wszystkich rekordach. Przypisz
  `cfg.suplaChannelNumber` oraz, jeśli potrzebny, `cfg.pressureChannelNumber`.
  Dla pomiaru temperatury sprawdź też `findFirstThermometerChannel()`.

## Konfiguracja, builder i dokumentacja

- GPIO pochodzą z `ChannelConfig`. W **GPIO Functions** przypisz SDA i SCL
  do tej samej grupy, zapisz i zrestartuj po zmianie pinów. W **I2C Sensors**
  włącz model i zapisz, aby wyszukać urządzenia. Zaznacz wybrane lokalizacje,
  zapisz i zrestartuj. Formularz powstaje z deskryptora.
- Zostaw przydział kanałów w `saveSelections()` → `applySelections()` →
  `addSensor()`. Wspólna ścieżka używa `findFreeSensorChannel()`, zachowuje
  kanały istniejących sond i wycofuje zmianę po błędzie zapisu.
- `I2CSensorConfig` zajmuje 4 bajty w istniejącym blobie `cfg`. Pole `slot`
  dzieli bajt z `enabled`. Wartość 0 zachowuje automatyczne wykrywanie
  starszych wpisów, 1–8 oznacza I2C 1, a 9–16 I2C 2. Trwale zapisuj tylko
  wybór użytkownika. Wynik automatycznej detekcji pozostaje w RAM.
  W GUI i diagnostyce używaj `getI2CSensorLocation(sensor)` dla konkretnego
  rekordu. Wariant z samym typem zwraca wynik automatycznej detekcji.
- Limit wszystkich rekordów, łącznie z OLED, wynosi 8 na ESP8266 i 16 na
  ESP32. Sam wybór lokalizacji nie powiększa `cfg` i nie tworzy kluczy.
  Osobno uwzględnij ustawienia sterownika i RAM każdej uruchomionej instancji.
- Przed nowym zapisem trwałym oceń liczbę kluczy, rozmiar i RAM ESP8266.
  Preferuj istniejący rekord zamiast nowych pól lub blobów. Nowe ścieżki
  poza `/supla-dev.cfg` wymagają eksportu i importu backupu.
- Dodaj opcję PL/EN w sekcji I2C `builder.yaml` i podbij jego `version`
  zgodnie z komentarzem w pliku. Opis ma zgadzać się z zakresem sterownika.
- W `UserManual.md` opisz flagę, modele, adresy, ograniczenia identyfikacji,
  zachowanie po błędzie i konieczność restartu po zmianie lokalizacji.
  Zwykły zapis ustawień używa wspólnego `WebMessage::requireRestart()`.
- Nie podbijaj `BUILD_VERSION`, nie generuj wydania ani commita bez zlecenia.

## Szablony JSON

W `src/src/template/template_board.cpp` sprawdź `i2cTemplateName()`.
Dla nowego typu dopisz pod jego flagą jedną nazwę używaną przez
`parseI2cSensors()` i `sendTemplateJson()`. Sprawdź import i eksport GPIO
SDA/SCL oraz numerów grup. Zachowaj działające mapowania Tasmota. Same GPIO
opisują magistralę, a model określa rozszerzenie NX `I2C_SENSORS`.

Rekord zawiera nazwę, włączenie (0/1), kanał SUPLA i ewentualny kanał
ciśnienia. Po kanałach można podać numer magistrali i adres dziesiętny.
Starszy zapis `["SHT4X",1,53]` wybiera automatycznie
jeden czujnik. Przy wielu egzemplarzach tego samego typu podaj każdemu
odrębną lokalizację. Poniższy fragment opisuje dwie sondy pod `0x44` (68)
i BME280 pod `0x76` (118). Pełny szablon musi zawierać pary SDA/SCL dla obu grup.

```json
{
  "I2C_SENSORS": [
    ["SHT4X", 1, 53, 1, 68],
    ["SHT4X", 1, 54, 2, 68],
    ["BME280", 1, 55, 63, 1, 118]
  ]
}
```

## Walidacja i zakończenie

Sprawdź diff i składnię zmienionej konfiguracji dostępnymi lokalnie narzędziami.

- Dla każdej prawidłowej pozycji sprawdź `slotFor(location(slot)) == slot`,
  w tym dla obu krańców zakresu adresów.
- Sprawdź różne adresy na jednej magistrali, ten sam adres na dwóch
  magistralach, konflikt tej samej pary, brak wolnego miejsca lub kanału
  oraz warianty z jedną magistralą i wyłączoną flagą.
- Sprawdź zachowanie kanałów po dodaniu drugiej sondy do starszej konfiguracji,
  odłączeniu jednej sondy, błędzie odczytu lub CRC i ponowieniu pomiaru.
- Sprawdź cykl eksport → import dla nowego modelu. Zachowaj typ, włączenie,
  kanały, wybrane lokalizacje oraz GPIO. Sprawdź odrzucanie nieobsługiwanych
  typów, adresów i powtórzonych kanałów.

Oddziel kontrolę statyczną od testów sprzętowych. Nie instaluj narzędzi do walidacji.
Kompiluj tylko po jawnym żądaniu wskazującym środowisko, zgodnie z `AGENTS.md`.

Podaj zmienione pliki, dokładne komendy walidacji i wyniki oraz ograniczenia.
Jeśli dodano konfigurację trwałą, raportuj koszt kluczy, rozmiaru i RAM;
jeśli wykorzystano istniejącą strukturę bez powiększania, wskaż to wprost.
