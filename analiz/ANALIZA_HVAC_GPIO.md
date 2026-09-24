# Analiza poziomu aktywnego wyjścia termostatu HVAC

## Cel i zakres analizy

Sprawdzenie, czy użytkownik może wybrać, czy fizyczne wyjście GPIO termostatu jest aktywowane poziomem LOW czy HIGH.

## Główne wnioski i obserwacje

### Stan obecny

Nie ma obecnie możliwości ustawienia poziomu aktywnego wyjścia HVAC.

1. `CHANNEL_HVAC` występuje na liście funkcji GPIO tylko w jednym wariancie, bez wariantu odwróconego.
2. `ChannelManager::processHvac()` zapisuje jedynie numer GPIO oraz kanał termometru; nie zachowuje informacji o polaryzacji.
3. `ChannelManager::initHvacs()` tworzy wyjście przez:

```cpp
new Supla::Control::InternalPinOutput(hvacConfig.outputGpio);
```

4. Konstruktor `InternalPinOutput(int pin, bool highIsOn = true)` domyślnie przyjmuje `highIsOn=true`.
5. Strona `GPIO Electrical Parameters` obsługuje Relay, LED, Status LED i Binary sensor, ale pomija HVAC.

W efekcie termostat zawsze uznaje HIGH za stan załączenia fizycznego wyjścia.

### Ryzyko

Dla modułu przekaźnikowego active LOW zachowanie będzie odwrócone: stan spoczynkowy może załączać przekaźnik, a żądanie grzania może go wyłączać. Jest to szczególnie istotne przy starcie urządzenia i sterowaniu ogrzewaniem.

## Rekomendowana poprawka

Wykorzystać istniejącą flagę `CHANNEL_FLAG_INVERTED`, bez nowego klucza konfiguracji:

1. Dodać stałą `CHANNEL_HVAC_INVERTED = channelInverted(CHANNEL_HVAC)`.
2. Dodać wariant odwrócony HVAC do `gpioFunctions`.
3. Rozszerzyć `HvacEntry` o `bool highIsOn`.
4. W `processHvac()` ustawić polaryzację na podstawie `channelIsInverted(c.type)`.
5. Przekazać ją jako drugi argument `InternalPinOutput(outputGpio, highIsOn)`.
6. Dodać HVAC do strony `GPIO Electrical Parameters`, aby użytkownik wybierał `Active LOW` lub `Active HIGH` tym samym mechanizmem co dla przekaźników.

Zgodnie z obecną semantyką formularza brak flagi oznacza `Active LOW`, a ustawiona flaga oznacza `Active HIGH`. Produkt nie jest jeszcze wdrożony produkcyjnie, dlatego HVAC zostaje ujednolicony z Relay bez migracji starszego zachowania.

## Wpływ na konfigurację

- Nowe klucze: 0.
- Zmiana rozmiaru zapisanej konfiguracji kanałów: 0 bajtów; polaryzacja mieści się w istniejących bitach pola `type`.
- Liczba wpisów KeyValue: bez zmian.
- RAM ESP8266: 1 bajt logiczny na aktywne wyjście HVAC w roboczej strukturze `HvacEntry` (z możliwym wyrównaniem struktury).
- Backup/restore: brak nowej ścieżki lub blobu; istniejący zapis kanałów przenosi flagę typu.

## Kryteria sukcesu

- Dla HVAC dostępny jest wybór `Active LOW`/`Active HIGH`.
- Wybrana wartość przetrwa restart.
- `InternalPinOutput` otrzyma właściwe `highIsOn`.
- Zmiana nie wpływa na polaryzację Relay, LED ani innych kanałów.

## Przyjęta decyzja

Domyślny `CHANNEL_HVAC` działa jako active LOW, a `CHANNEL_HVAC_INVERTED` jako active HIGH. Nie jest wymagana migracja istniejących konfiguracji.
