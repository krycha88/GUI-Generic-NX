# Cel i zakres analizy

Ustalenie przyczyny komunikatu `Unsupported template functions: 32` po zastosowaniu szablonu Tasmota dla Gosund SP111 v1.4.

# Główne wnioski i obserwacje

- Wartość `32` jest poprawna i odpowiada `NewButton1` w `src/src/template/tasmota_functions.h`.
- Importer mapuje `NewButton1` na `CHANNEL_BUTTON` w `TemplateParameter::mapTemplateToFunction()`.
- `getFunctionByType(CHANNEL_BUTTON)` zwraca pustą funkcję, jeśli firmware zbudowano bez flagi `SUPLA_BUTTON`, ponieważ wpisy przycisków w `src/src/device/device_config.cpp` są objęte `#ifdef SUPLA_BUTTON`.
- W bieżącym `platformio.ini` flaga jest wyłączona (`;-D SUPLA_BUTTON`).
- Nie jest to błąd numeru funkcji w szablonie; komunikat wynika z wyłączenia obsługi przycisków w kompilacji.
- Ten sam szablon wymaga również obsługi przekaźnika (`224`) oraz pomiaru energii HLW/BL (`2624`, `2656`, `2720`), więc odpowiednie flagi muszą być aktywne, jeśli wszystkie elementy mają zostać zaimportowane.

# Rekomendacje / kolejne kroki

W `platformio.ini` należy włączyć co najmniej:

```ini
-D SUPLA_BUTTON
```

Dla pełnej obsługi podanego szablonu należy również zweryfikować/włączyć:

```ini
-D SUPLA_RELAY
-D SUPLA_HLW8012
```

Po zmianie należy skompilować wyłącznie używane środowisko na wyraźne polecenie użytkownika i ponownie zastosować szablon. Oczekiwany wynik: funkcja `32` zostaje zaimportowana jako przycisk, bez komunikatu o braku obsługi.
