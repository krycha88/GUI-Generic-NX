# GUI-Generic-NX

Oprogramowanie dla urządzeń ESP8266 i ESP32 współpracujących z SUPLA, z panelem WWW do konfiguracji połączenia, GPIO i funkcji urządzenia. Projekt korzysta z frameworka Arduino i PlatformIO.

[Instrukcja użytkownika](UserManual.md) · [Wydania i źródła](https://github.com/krycha88/GUI-Generic-NX/releases) · [Build CI](https://github.com/krycha88/GUI-Generic-NX/actions/workflows/build-only.yml) · [Zgłaszanie problemów](https://github.com/krycha88/GUI-Generic-NX/issues)

## Możliwości

Zakres funkcji zależy od wybranego środowiska oraz flag `SUPLA_*` w [platformio.ini](platformio.ini). Projekt pozwala przygotować firmware między innymi do:

- sterowania przekaźnikami, roletami, oświetleniem RGBW i HVAC;
- obsługi przycisków, wejść binarnych i ekspanderów I/O;
- odczytu czujników temperatury, wilgotności, ciśnienia, oświetlenia i energii;
- wyświetlania danych na OLED;
- konfiguracji Wi-Fi, SUPLA i opcjonalnych integracji MQTT oraz Zigbee;
- tworzenia kopii konfiguracji i aktualizacji przez HTTP, jeśli odpowiednie funkcje są włączone.

Panel WWW udostępnia konfigurację sprzętu oraz podgląd wartości kanałów. Szczegółowe ustawienia i wymagane flagi opisuje [UserManual.md](UserManual.md).

## Przygotowanie projektu

Potrzebujesz Git oraz PlatformIO Core lub rozszerzenia PlatformIO IDE do Visual Studio Code. Workflow CI korzysta z Pythona 3.11.

Pobierz repozytorium i otwórz jego katalog jako projekt PlatformIO:

```sh
git clone https://github.com/krycha88/GUI-Generic-NX.git
cd GUI-Generic-NX
```

Przy instalacji PlatformIO Core przez Python możesz użyć:

```sh
python -m pip install platformio
```

Zachowaj katalogi `lib/`, `scripts/`, `patches/` i `partitions/` z repozytorium. Skrypt przygotowawczy uruchamiany przez PlatformIO stosuje poprawki do dołączonej biblioteki SUPLA i wymaga dostępnego polecenia `git`.

## Wybór sprzętu i funkcji

Konfiguracja kompilacji znajduje się w [platformio.ini](platformio.ini). Podstawowe środowiska to:

| Środowisko | Konfiguracja płytki w projekcie |
| --- | --- |
| `GUI-Generic-NX_ESP8266` | `esp8285`, układ pamięci `eagle.flash.4m1m.ld` |
| `GUI-Generic-NX_ESP32` | `esp32dev`, partycje `partitions/min_spiffs_4mb.csv` |
| `GUI-Generic-NX_ESP32C3` | `esp32-c3-devkitm-1` |
| `GUI-Generic-NX_ESP32C5` | `esp32-c5-devkitc-1` |
| `GUI-Generic-NX_ESP32S2` | `esp32-s2-saola-1` |
| `GUI-Generic-NX_ESP32S3` | `esp32-s3-devkitc-1` |
| `GUI-Generic-NX_ESP32C6_ZIGBEE_4MB` | ESP32-C6, wariant Zigbee z pamięcią 4 MB |
| `GUI-Generic-NX_ESP32C6_ZIGBEE_8MB_OTA` | ESP32-C6, wariant Zigbee z pamięcią 8 MB i aktualizacją OTA |

Przed kompilacją sprawdź zgodność płytki, rozmiaru flash i układu partycji ze swoim urządzeniem. Sama nazwa rodziny ESP nie wystarcza do wyboru właściwego obrazu.

Wspólne funkcje włącza sekcja `[common_app_flags]`, na przykład:

```ini
build_flags =
    -D SUPLA_RELAY
    -D SUPLA_BUTTON
    ;-D SUPLA_BME280
```

Linia z `;` jest komentarzem. Aby włączyć BME280, usuń średnik przed `-D SUPLA_BME280` w istniejącej konfiguracji. Zachowaj pozostałe flagi oraz dziedziczenie sekcji. Poszczególne środowiska mogą dodawać własne funkcje.

Włączaj potrzebne funkcje z uwzględnieniem dostępnej pamięci, szczególnie na ESP8266. Przypisania pinów konfigurujesz następnie w panelu WWW w sekcji GPIO.

## Kompilacja

Uruchom polecenie dla wybranego środowiska w katalogu projektu.

ESP8266:

```sh
pio run -e GUI-Generic-NX_ESP8266
```

ESP32:

```sh
pio run -e GUI-Generic-NX_ESP32
```

Dla pozostałych wariantów podaj dokładną nazwę środowiska z `platformio.ini`. Polecenie `pio run` bez `-e` korzysta z `default_envs`, obecnie `GUI-Generic-NX_ESP8266`.

Wynikowy obraz aplikacji znajduje się w:

```text
.pio/build/<środowisko>/firmware.bin
```

Przy pierwszej kompilacji PlatformIO pobiera wymagane narzędzia i pakiety, więc potrzebuje dostępu do Internetu. Obraz aplikacji ESP32 nie jest pełnym obrazem flash zawierającym bootloader i tablicę partycji.

## Wgrywanie i konfiguracja

Po podłączeniu zgodnego urządzenia przez USB możesz skompilować i wgrać firmware poleceniem, na przykład dla ESP32:

```sh
pio run -e GUI-Generic-NX_ESP32 -t upload
```

W razie potrzeby wskaż port przez `--upload-port COM5` lub odpowiednią nazwę portu w swoim systemie. Sposób wejścia w tryb programowania zależy od płytki.

Po uruchomieniu urządzenia skonfiguruj połączenie sieciowe i SUPLA, a następnie przypisania GPIO oraz parametry włączonych funkcji w panelu WWW. Szczegóły konfiguracji poszczególnych funkcji znajdziesz w [instrukcji użytkownika](UserManual.md).

## Automatyczny build i Releases

Workflow [Build GUI-Generic-NX CI](.github/workflows/build-only.yml) uruchamia się ręcznie w zakładce **Actions** przez **Run workflow**. Buduje środowiska `GUI-Generic-NX_ESP8266` oraz `GUI-Generic-NX_ESP32`.

Po poprawnym zakończeniu obu kompilacji tworzy wydanie w [Releases](https://github.com/krycha88/GUI-Generic-NX/releases) z archiwum ZIP źródeł z kompilowanego commita. Tag ma format `ci-sources-<numer uruchomienia>-<numer próby>`, a opis zawiera identyfikator commita i link do przebiegu CI.

Ten workflow publikuje kopię źródeł; obecnie nie dołącza plików firmware do wydania.

## Zgłaszanie problemów

W [zgłoszeniu](https://github.com/krycha88/GUI-Generic-NX/issues) podaj model płytki, wielkość flash, nazwę środowiska, wersję lub commit projektu oraz włączone flagi `SUPLA_*`. Przy błędzie kompilacji dołącz polecenie i komunikat błędu. Usuń hasła i inne dane dostępowe przed publikacją konfiguracji lub logów.

## Licencja

Kod i dokumentacja autorstwa projektu w tej rewizji są udostępniane na licencji **GPL-3.0-or-later**. Biblioteki zewnętrzne i osadzone zasoby zachowują własne warunki licencyjne.

Pełny tekst i zakres licencji: [LICENSE](LICENSE), [LICENSING.md](LICENSING.md) oraz [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
