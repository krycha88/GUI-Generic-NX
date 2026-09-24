# Analiza rozdzielenia LED w Gosund SP111 v1.1

## Cel i zakres analizy

Ustalenie, dlaczego po imporcie szablonu Tasmota obie diody SP111 działają równocześnie, oraz wskazanie bezpiecznej poprawki bez jej wdrażania.

Analizowany szablon:

```json
{"NAME":"Gosund SP111 v1.1","GPIO":[56,0,158,0,132,134,0,0,131,17,0,21,0],"FLAG":0,"BASE":45}
```

## Główne wnioski i obserwacje

### Znaczenie istotnych wpisów szablonu

Szablon ma 13 pól, więc na ESP8266 jest rozpoznawany jako stary format i konwertowany do nowych identyfikatorów funkcji.

| GPIO | Wartość stara | Funkcja Tasmota | Konwersja |
|---:|---:|---|---:|
| 0 | 56 | `Led1i` — odwrócona LED 1 | `NewLed1i` (320) |
| 2 | 158 | `LedLinki` — odwrócona LED połączenia/statusu | `NewLedLinki` (576) |
| 4 | 132 | `HLWBLCF1` | 2656 |
| 5 | 134 | `BL0937CF` | 2720 |
| 12 | 131 | `HLWBLSELi` | 2624 |
| 13 | 17 | `Button1` | 32 |
| 15 | 21 | `Relay1` | 224 |

Template prawidłowo niesie dwie różne role: GPIO0 jest LED przekaźnika, a GPIO2 jest LED połączenia/trybu konfiguracyjnego.

### Miejsce utraty informacji

W `TemplateParameter::mapTemplateToFunction()` zarówno `NewLed1i`, jak i `NewLedLinki` są mapowane na ten sam `CHANNEL_LED_INVERTED`.

W `TemplateParameter::getFunctionIndexFromEnum()`:

- `NewLed1i` otrzymuje grupę 1;
- `NewLedLinki` nie ma osobnej obsługi i przez fallback również otrzymuje grupę 1.

Po imporcie oba GPIO mają więc identyczną reprezentację: typ `CHANNEL_LED_INVERTED`, grupa 1.

### Skutek w czasie uruchamiania

`ChannelManager::processLedStatus()` dla każdego LED grupy 1 wykonuje dwie niezależne czynności:

1. tworzy `Supla::Device::StatusLed`, czyli obsługę stanu urządzenia/trybu konfiguracji;
2. przypisuje ten sam GPIO jako `ledGpio` przekaźnika o tej samej grupie.

Obie diody grupy 1 zostają zatem potraktowane jednocześnie jako statusowe i przekaźnikowe. Dodatkowo pojedyncze pole `RelayEntry::ledGpio` powoduje, że ostatnio przetworzona LED nadpisuje wcześniejszą jako wskaźnik przekaźnika; kolejność kanałów staje się istotna.

### Przyczyna źródłowa

Model wewnętrzny rozróżnia numer grupy LED, ale nie rozróżnia jej roli. Semantyka Tasmota `LedLink(i)` zostaje utracona podczas importu, a kod wykonawczy zakłada, że LED grupy 1 pełni obie role.

## Możliwe rozwiązania

### A. Osobny typ kanału dla LED statusowej — rekomendowane

Dodać wewnętrzny typ, np. `CHANNEL_STATUS_LED`, z wariantem odwróconym.

- `LedLink`/`LedLinki` importować jako LED statusową;
- `Led1..4` zachować jako LED przekaźnikowe powiązane grupą z przekaźnikiem;
- w `processAllChannels()` kierować statusową wyłącznie do `Supla::Device::StatusLed`;
- zwykłą `CHANNEL_LED` kierować wyłącznie do `PinStatusLed` przekaźnika;
- w eksporcie statusową mapować z powrotem na `NewLedLink`/`NewLedLinki`.

Zalety: zachowanie znaczenia szablonu, symetryczny import/eksport, jednoznaczna konfiguracja w GUI. Ryzyko: wymaga ostrożnego dodania wartości enum bez zmiany istniejących numerów oraz migracji zachowania dotychczasowych konfiguracji.

### B. Flaga roli w `ChannelConfig`

Dodać pole/bit określający `status`, `relay` albo oba.

Zalety: pozwala zachować dotychczasowy typ i opcjonalnie modelować starsze zachowanie. Wady: zmienia zapis konfiguracji i rozmiar/format struktury, wymaga migracji oraz kontroli zgodności ESP8266; jest większą zmianą niż osobny typ mieszczący się w istniejących bitach typu.

### C. Specjalna umowa oparta na numerze grupy

Przeznaczyć np. grupę 0 dla `LedLink` i zmienić kod wykonawczy oraz eksport.

Zalety: bez nowego pola. Wady: grupa 0 jest obecnie normalizowana do 1 w części kodu, UI operuje na grupach sterowania, a znaczenie byłoby ukryte i kruche. Rozwiązanie niezalecane.

### D. Poprawka tylko dla tego szablonu/GPIO

Rozdzielić GPIO0 i GPIO2 na podstawie nazwy urządzenia lub numeru pinu.

Niezalecane: naprawia jeden model, łamie ogólność importera i nie rozwiązuje wszystkich szablonów z `LedLink`.

## Rekomendacje / kolejne kroki

1. Zastosować wariant A jako ogólną korektę semantyki Tasmota, nie wyjątek dla SP111.
2. Zachować numery istniejących `ChannelType`; nową wartość dopisać na końcu enum, aby nie reinterpretować zapisanej konfiguracji.
3. Ustalić zgodność wsteczną: najbezpieczniej pozostawić dotychczasowe `CHANNEL_LED` jako zachowanie legacy albo podczas ładowania rozdzielać rolę według jawnej, wersjonowanej migracji.
4. Zapewnić symetrię: `LedLink(i) -> CHANNEL_STATUS_LED(_INVERTED) -> LedLink(i)` oraz `LedN(i) -> CHANNEL_LED(_INVERTED), grupa N -> LedN(i)`.
5. Dodać skoncentrowane testy importu podanego JSON: GPIO2 tylko status/config, GPIO0 tylko stan przekaźnika 1, GPIO15 przekaźnik 1.
6. Sprawdzić ręcznie tryby: start, łączenie, brak sieci, wejście/wyjście z konfiguracji oraz przełączanie przekaźnika.

## Ocena wpływu

- Zakres kodu: importer/eksporter template, typ kanału, inicjalizacja LED oraz pozycja LED w formularzu GPIO.
- Konfiguracja trwała: nowy klucz nie jest potrzebny; przy użyciu istniejącego pola `type` liczba kluczy i rozmiar serializacji nie wzrastają.
- ESP8266 RAM/flash: wpływ pomijalny dla wariantu A; brak dynamicznych kolekcji i nowych rekordów.
- Ryzyko główne: zmiana zachowania istniejących ręcznie skonfigurowanych LED grupy 1, dlatego kompatybilność legacy musi być świadomą decyzją przed implementacją.
- Flaga kompilacji: to korekta istniejącej obsługi LED/template, nie nowa funkcja użytkowa; osobna flaga `SUPLA_*` nie wydaje się potrzebna.

## Kryterium sukcesu dla SP111

- GPIO2 (zielona, `LedLinki`) sygnalizuje status/tryb konfiguracji i nie śledzi przekaźnika.
- GPIO0 (niebieska, `Led1i`) śledzi wyłącznie przekaźnik na GPIO15.
- Eksport po imporcie zachowuje rozróżnienie `LedLinki` i `Led1i`.
