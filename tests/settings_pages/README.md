# Testy domyślnych stron ustawień

## Lokalne testy patchy

```powershell
python -m unittest discover -s tests/settings_pages -v
```

Wymagają Python i Git; nie kompilują firmware. Sprawdzają rzeczywisty skrypt
z atrapami PlatformIO i procesu Git oraz cały łańcuch patchy na kopii ich
plików docelowych. Biblioteka robocza pozostaje bez zmian. Obsługują bibliotekę
czystą albo ze wszystkimi trzema patchami; stan częściowy jest błędem.
Porównanie treści normalizuje końce linii Windows.

Na GitHubie: po wypchnięciu workflow na domyślną gałąź otwórz **Actions →
Settings pages tests → Run workflow**, wybierz gałąź i uruchom testy.
Workflow pobiera bibliotekę `lib/supla-device` razem z repozytorium i uruchamia
wyłącznie lokalne testy patchy. Nie instaluje PlatformIO, nie kompiluje firmware
i nie łączy się z urządzeniem. Wynik jest w kroku **Run patch tests**.

## Formularze na urządzeniu

Skrypt `device_forms.py` wymaga zainstalowanego Playwright dla Python i jego
przeglądarki Chromium. Nie instaluje zależności automatycznie. Używaj urządzenia
testowego z firmware używającym domyślnych osobnych stron, poza trybem konfiguracji.
W trybie konfiguracji restart i kontrola dostępności mogą zachowywać się inaczej.

Odczyt stron, formularzy, tokenów CSRF i markerów:

```powershell
python tests/settings_pages/device_forms.py --device http://192.168.1.41
```

Testy odrzucania niepoprawnych POST, rzeczywistego SAVE w przeglądarce,
izolacji stron i przywrócenia ustawień:

```powershell
python tests/settings_pages/device_forms.py --device http://192.168.1.41 --write
```

Dodatkowo restart i sprawdzenie trwałości:

```powershell
python tests/settings_pages/device_forms.py --device http://192.168.1.41 --write --restart
```

`--write` upoważnia skrypt do wysyłania POST i tymczasowej zmiany Status LED.
`--restart` upoważnia do restartu. W razie HTTP Basic Auth ustaw zmienne środowiska
SUPLA_TEST_USER i SUPLA_TEST_PASSWORD; nie przekazuj hasła w argumentach.

Skrypt automatycznie dołącza Ethernet i skonfigurowane termostaty, jeśli mają
odnośniki w interfejsie. Po zapisie Additional porównuje widoczne wartości na
wszystkich wykrytych stronach. Oryginalna wartość LED jest przywracana w `finally`,
także po błędzie testu. Jeśli urządzenie pozostanie niedostępne, przywrócenie może
się nie udać: skrypt zgłasza błąd oraz wartość LED do ręcznego odtworzenia.
Nie zapisuje haseł i certyfikatów w migawkach ani plikach.

## Granice pokrycia

Testy urządzenia zmieniają wyłącznie LED przez formularz Additional; nie zmieniają
Wi-Fi, protokołów, Ethernet ani limitów HVAC. Sprawdzają ich widoczne wartości jako
kontrolę izolacji. Nie dowodzą izolacji ukrytych ustawień ani poprawności zapisu
każdego rodzaju pola. Restart musi mieć zaobserwowaną niedostępność i powrót;
brak tej obserwacji kończy test błędem, a nie pozornym sukcesem.

Parser C++ SettingsFields oraz funkcje includes/renderElement/saveForm mają
testy hostowe uruchamiane dodatkowo przez workflow. Lokalnie, na żądanie:

```powershell
python -B tests/settings_pages/run_host.py --cxx g++
```

Wymagają kompilatora C++17; budują wyłącznie program testowy w katalogu
tymczasowym. Nagłówek parsera pochodzi bezpośrednio z projektu, a funkcje
zapisu są pobierane z aktualnego settings_pages.cpp. Żądania HTTP, elementy
konfiguracji i renderery SUPLA/MQTT są atrapami. Testy obejmują fragmentację
HTML, checkbox/radio, disabled, script/style, granicę długości nazwy,
izolację SUPLA/MQTT/Additional oraz brak wywołań handlerów po odrzuceniu
duplikatu, obcego pola, niepoprawnego markera i brakującej kontrolki.
Nie sprawdzają rzeczywistych handlerów biblioteki ani walidacji tokena CSRF
w serwerze. Wariant hostowy włącza SUPLA_HVAC i gałąź ESP32/W5500:
sprawdza rzeczywisty wybór termostatu, odrzucanie błędnego kanału oraz pól
i markerów innego termostatu, izolację Additional/HVAC/Ethernet, przekazanie
błędu save() oraz zapis Ethernet z niezaznaczonym checkboxem.
Handler zapisu HVAC i konfiguracja Ethernet pozostają atrapami: testy nie
sprawdzają zakresów temperatur, harmonogramów, adresów IP ani trwałości danych.
Testy zapisu HVAC (poprawne/błędne limity, harmonogramy, izolacja termostatów)
wymagają osobnego scenariusza i bezpiecznej konfiguracji urządzenia testowego.
Nie uruchamiaj testów z zapisem równocześnie z innym edytorem konfiguracji.
