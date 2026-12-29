# GUI-Generic-NX – Strict Agent Instructions

This is an embedded PlatformIO project for ESP8266 and ESP32. These rules are
intentionally strict to keep context, token usage, and the change set small.

## Scope and token budget

* Treat the user's request as the complete scope. Do not infer extra work.
* Before editing, locate the single file and nearest function that directly
  controls the requested behavior.
* Read only the relevant function, its immediate callers/callees, and a nearby
  test or configuration when needed. Do not scan the whole repository.
* Search by exact filename, symbol, or error first. Avoid broad recursive
  searches, generated files, `managed_components/`, and unrelated libraries.
* Do not inspect git history, blame, or unrelated files unless the local code is
  insufficient to answer a concrete question.
* Prefer one focused edit. Do not create a plan for a trivial change.
* If the request is ambiguous, ask one concise clarification question instead
  of exploring multiple possible implementations.
* Keep responses and work logs concise. Report only changed files, validation,
  and blockers.

## Change boundaries

* Change only files required by the request. Do not reformat surrounding code.
* Do not refactor, rename, reorganize, modernize, or clean up code "while here".
* Do not change public APIs, behavior outside the requested path, build flags,
  dependencies, or board support without explicit approval.
* Do not add abstractions unless the requested fix cannot be implemented locally.
* For new hardware support, start from the closest existing feature and use the
  library's native API. Add project code only where the requested behavior
  needs it.
* Do not modify generated files, `managed_components/`, or third-party library
  code unless the user explicitly names that file or directory.
* Preserve existing style and user changes. Never revert unrelated work.
* Do not add comments, documentation, tests, or logging unless needed for the
  requested behavior or explicitly requested.

## SuplaDevice versions by platform

* ESP8266 uses the frozen `SuplaDevice` 26.8 in `lib/supla-device/` with
  `patches/esp8266/`. Keep this version pinned unless the user explicitly
  requests an ESP8266 library update. Do not copy ESP32 updates or patches
  into the ESP8266 tree.
* ESP32 uses `SuplaDeviceESP32` in `lib/supla-device-esp32/` with
  `patches/esp32/`. For a requested SuplaDevice update, use
  `scripts/update_supla_device.py` for ESP32 only.
* Preserve the library selection, `lib_ignore` and platform-specific patch
  paths in `scripts/patch_supla_device.py`. Keep the 693888-byte
  `firmware.bin` limit for `GUI-Generic-NX-ESP8266-1MB-HashBuilder`.
* Check shared NX code against the frozen ESP8266 API. If a newer API
  is available only on ESP32, guard its use with `ARDUINO_ARCH_ESP32`
  and preserve the existing ESP8266 behavior.

## Copyright and licensing

* Add SPDX copyright and license headers to every new project-authored source
  file. The project's default license is `GPL-3.0-or-later`; see `LICENSING.md`.
  For new C/C++ files, use the actual author and applicable year, for example:

  ```cpp
  // SPDX-FileCopyrightText: 2026 krycha88
  // SPDX-License-Identifier: GPL-3.0-or-later
  ```

* Use the file format's valid comment syntax (`#` for Python or shell scripts).
  Preserve shebangs and encoding declarations. For formats without comments,
  such as JSON, use an adjacent `.license` file or scoped REUSE annotations.
* Preserve existing copyright holders, years and license grants. Do not
  replace them with the example above or guess authorship, dates or licenses.
  Third-party code, copied fragments, fonts and icons retain their own terms.
* Do not edit third-party libraries or generated files just to add the project
  header. If provenance is unresolved, record the exception in
  `THIRD_PARTY_NOTICES.md` instead of asserting a new license over it.

## Embedded requirements

* Never use `delay()` or blocking `while` loops.
* Use `millis()`-based scheduling for timing.
* Do not use Arduino `String` unless explicitly justified in the response.
* Prefer fixed-size buffers and `snprintf()`.
* Avoid unnecessary dynamic allocation and consider ESP8266 RAM limits.
* Preserve compatibility with existing ESP8266 and ESP32 environments unless
  the user explicitly targets one platform.

## Editing and validation

* Make the smallest compilable change that can test the current hypothesis.
* Do not run PlatformIO or compile automatically after editing, even when a
  build task or terminal is available. Compilation requires an explicit request
  in the current user message.
* When compilation is explicitly requested, build only the one environment
  named by the user, for example: `pio run -e <environment>`.
* Never compile multiple ESP environments in one task unless the user lists
  each environment explicitly.
* If the user asks only for a code change, finish after a lightweight local
  check or state that compilation was intentionally skipped.
* Do not upload firmware, start a monitor, install packages, or run destructive
  commands unless explicitly requested in the current user message.
* Do not claim success without reporting the exact validation command and result.
* If validation is unavailable or fails for an unrelated reason, state that
  briefly and stop; do not expand the task to repair unrelated problems.

## Default response

Report:

1. What changed, in one or two sentences.
2. Which focused command was run and whether it passed.
3. Any remaining blocker or unverified assumption.

## Token usage optimization

Token efficiency is important.

Do not perform:

- repository analysis,
- architecture analysis,
- dependency analysis,
- full directory listings,
- cross-repository searches,
- broad searches in lib/supla-device/.

Assume project structure is already known.

For every task:

1. Search for the exact symbol, function, filename or class mentioned in the request.
2. Read only the minimum code required.
3. Stop searching when the implementation location is identified.
4. Implement the change immediately.

Never provide:

- repository summaries,
- architecture summaries,
- file inventories,
- implementation plans,

unless explicitly requested.

Prefer direct edits over investigation.

The goal is to minimize token consumption and context usage.

## Configuration storage requirements

Configuration storage is limited and must be treated as a scarce resource.

Every new persistent configuration key or blob stored outside
`/supla-dev.cfg` must also be added to the export list in
`src/src/backup/backup_restore.cpp`. Verify that restore accepts the same path.

Before adding any new persistent configuration:

1. Estimate the serialized size impact.
2. Estimate the worst-case number of generated keys.
3. Consider ESP8266 configuration limits first.
4. Avoid fixed-size storage for optional features.

Prefer:

- storing only configured elements,
- variable-length collections,
- compact key names,
- shared configuration structures,
- omission of default values.

Avoid:

- per-slot configuration for unused elements,
- serialization of empty records,
- reserving configuration entries for maximum capacity,
- large fixed arrays stored in configuration.

Every new configuration feature must scale efficiently when:

- only 1 element is configured,
- maximum supported elements are configured.

The storage cost for a single configured element should be close to the minimum required to represent that element.

Do not serialize unused ladder buttons, channels, inputs or outputs.

Before implementing a new configuration model, evaluate:

- serialized size,
- key count,
- worst-case ESP8266 usage,
- backward compatibility.

If a simpler storage model can reduce storage by more than 25%, prefer the simpler model.

## Configuration design rules

Before introducing new persistent configuration:

1. Calculate the serialization cost of a single configuration item.
2. Calculate the worst-case serialized size.
3. Calculate the total number of generated KeyValue entries.
4. Estimate RAM impact on ESP8266.

Prefer:

- a single versioned configuration blob,
- grouped structures,
- variable-length collections,
- storing only configured elements.

Avoid:

- one KeyValue entry per field,
- one KeyValue entry per slot,
- one KeyValue entry per text string,
- serialization of empty/default values,
- automatic creation of unused entries.

The implementation should be efficient in both cases:

- one configured item,
- maximum configured items.

Before implementing configuration storage, compare:

A) current design
B) compact blob design

and justify why the selected solution is optimal for ESP8266 configuration limits.

For every new persistent feature report:

- number of generated keys,
- worst-case serialized size,
- ESP8266 impact,
- why a blob was or was not used.

## Template mapping changes

Follow the closest existing mapping, such as relays for numbered GPIO inputs
and outputs. Use standard Tasmota codes and their supported settings and group
numbers by default. Extend the NX format only when the user requests template
support for a setting that Tasmota cannot represent.

For every new template mapping:

Verify:

1. Export mapping exists.
2. Import mapping exists.
3. Reverse mapping is symmetrical.

Only add code when at least one of the above is missing.

Do not modify working mappings.

When adding a GPIO function to `enum FunctionNew` in
`src/src/template/tasmota_functions.h`, update `builder.yaml` in the same change:

* Add the exact enum name to the `gpio` list of the `SUPLA_*` option that the
  template should enable, for example `SPI.SUPLA_THERMOCOUPLE.gpio`.
* For a function that requires no builder option, add its name to
  `GPIO.noOption` so the builder recognizes it in templates.
* If consecutive GPIO codes represent the same function, list the first enum
  name in the applicable `gpio` or `GPIO.noOption` list and set its entry under
  `GPIO.ranges` to the number of codes, including the first.
* Check the entry against `builder.schema.json`.

## Existing implementation verification

Before adding new code:

1. Verify whether the requested mapping already exists.
2. Verify both directions:
   - import
   - export

If both paths already exist and are symmetrical:

- do not modify code,
- report the existing implementation,
- explain why no change is required.

Avoid duplicate mappings, duplicate handlers and redundant code.

## Channel allocation and shared validation

When implementing a new sensor or feature:

* Check the existing allocation and validation mechanisms in
  `src/src/device/device_config.h` before adding local channel logic.
* Add new GPIO assignments and functions through the existing GPIO Parameters
  mechanism, reusing its validation and saving path. Do not create separate
  pin configuration fields on feature pages or new persistent pin storage
  in feature-specific structures, keys or blobs.
* For all GPIO-managed features, use `ChannelConfig` as the sole source of GPIO
  assignments and channel numbers. Do not duplicate them in feature storage;
  a runtime snapshot for hardware/ISR use is allowed.
* Reuse `findFreeSensorChannel()` / `findLowestFreeSuplaChannel()` for allocation
  and `isSuplaChannelRangeAvailable()` where a conflict check is required.
  Do not add per-sensor `channelAvailable()` wrappers that repeat local
  configuration, runtime registry and Zigbee checks.
* Check fixed channel numbers before creating the runtime object. Do not
  blindly apply a free-channel checker to an already registered own channel.
* Saving parameters for an already assigned sensor must not repeat channel
  allocation or runtime/Zigbee checks performed by the configuration path.
* Preserve necessary conflict protection: do not assume `setChannelNumber()`
  rejects collisions; the library may renumber another channel. Keep sensor
  pin and measurement-range validation where required.

## Adding energy meters

* For energy totals persisted by NX, follow `src/src/sensor/CSE_7761.cpp` and
  add the driver's feature flag to the `SUPLA_LOCAL_METER_STATE` condition in
  `src/src/device/meter_state_eeprom.h`. Meters such as PZEM restore totals
  directly from the measurement module.
* Keep `uint64_t savedEnergy[2] = {0, 0};` in RAM per channel. After updating
  a reading, call `eeprom.checkEnergyThreshold(savedEnergy, total)`. For a
  bidirectional channel, use imported plus exported energy as `total` in all
  three adapter calls. For raw units other than 0.01 Wh, pass the number of
  raw units per 0.01 Wh to the threshold check, as in `INA219.h`.
* In `onLoadState()`, read the stored fields and call
  `eeprom.restoreEnergy(savedEnergy, total)`. In `onSaveState()`, always call
  `eeprom.writeEnergy(savedEnergy, total, fields...)` with the energy fields
  in their EEPROM order and types. Only meter-triggered saves require 10 Wh
  and 30 minutes. Earlier shared saves include current energy, and the adapter
  updates the reference only after a successful commit.

## Adding I2C sensors

* Extend the existing I2C path; do not add a separate scanner or manual
  per-sensor bus/pin configuration.
* Append new `I2CSensorType` values in `src/src/device/device_types.h` without
  changing existing values, because they are stored in configuration.
* Guard the sensor descriptor, driver and initialization with its `SUPLA_*`
  flag. Add an independent sensor flag to the existing `SUPLA_I2C_SENSOR_UI`
  capability in `device_types.h`; reuse the derived `SUPLA_I2C` capability.
* Add one `I2CSensorDesc` entry in
  `src/src/sensor/i2c_sensor_parameter.cpp`: default address, label, primary
  and secondary channel bases, alternate address and chip ID. Label the last
  two values with `/* alternateAddress */` and `/* chipIdD0 */` as in the
  existing entries; 0 means absent. Keep these values in this table instead
  of adding a per-model switch to `detectI2CSensor()`. `chipIdD0` checks
  register `0xD0` only; use a different read path when a sensor's
  identification protocol requires it.
* Reuse `detectI2CSensor()` in `ChannelManager::initI2C()`. Detection tries
  configured I2C 1 before I2C 2 (`SUPLA_SECOND_I2C`) and only declared
  addresses. An ACK confirms an address, not a sensor model; use a safe
  chip-ID check when supported. Preserve the current one-device-per-type model.
* Pass the selected `TwoWire *` and detected address to the driver. Use the
  same bus/address for initialization, reads and every retry; never fall
  back silently to a library's default `Wire` during recovery.
* Keep SUPLA sensor wrappers that need project changes in
  `src/src/sensor/<sensor>.h`, following BME280, BMP280, BMP180, AHT and
  BH1750. Add bus support directly there instead of creating adapter layers
  or modifying third-party files. Include the project wrapper from
  `channel_manager_config.h`. Preserve the upstream authors and license
  when copying a wrapper, and include only its required dependencies.
* Reuse the shared channel allocation on save and the checks before runtime
  construction in `initI2C()`. Do not allocate channels again during startup.
* UI and diagnostics must use `getI2CSensorLocation()` rather than displaying
  a default address as a detected one. Detection is a startup RAM snapshot;
  moving devices requires restart. Do not persist detected bus/address.
* Document the flag, supported addresses and identification limitations in
  `UserManual.md`. Check the paths for either bus, alternate addresses,
  missing devices, retry behavior and disabled flags. Compile only on an
  explicit request naming the environment.

## New feature requirements

Every new user-visible feature must be protected by an appropriate SUPLA_* compile-time flag.
Small extensions of an existing feature must reuse its existing flag rather than introduce a new one.

Before implementing:

1. Check existing SUPLA_* flags in platform.ini.
2. Reuse the current feature-flag pattern.
3. Add a new flag only for an independent feature that cannot be mapped to an existing one.

Requirements:

- Feature disabled => no code execution, no UI elements, no menu entries.
- Prefer compile-time exclusion over runtime conditions.
- Existing firmware behavior must remain unchanged when the flag is disabled.
- Document the flag in UserManual.md if it affects user-visible functionality.

## New feature flags

Independent new features require their own SUPLA_* compile-time flag.
Do not add flags for minor settings, corrections, validation, or UI improvements
within an existing feature. Guard their code, UI, and configuration with the
existing feature flag. For example, BME280 altitude correction uses SUPLA_BME280.

Naming rules:

- Follow the existing SUPLA_* convention.
- Name the feature itself, not the UI.
- Avoid SUPLA_FEATURE_*.
- Avoid UI-specific names unless the feature is UI-only.

Examples:

SUPLA_HVAC
SUPLA_RGBW
SUPLA_OLED
SUPLA_CCT

Feature disabled:

- no UI elements
- no menu entries
- no configuration
- no runtime objects
- no background processing

Feature enabled:

- full feature availability

Prefer compile-time exclusion (#ifdef SUPLA_*) over runtime checks.

When the same combination of feature flags guards multiple places, define one
derived capability flag, such as `SUPLA_GPIO_CONFIG_LINKS`, and use `#ifdef` on
that flag at each site. Maintain the constituent feature list in one location:
locally for one translation unit, or in an existing shared configuration header
when several files need it. A derived flag is internal; do not add a separate
build option or builder entry for it.

## Configuration Page Layout

When a configuration page contains logically different groups of settings:

- split the page into separate sections/tabs;
- keep a single Save button for the entire page whenever possible;
- do not create separate save workflows unless the data is stored independently;
- use the Lua Scripts tab layout for pages with multiple tasks.

Examples:

### Preferred

OLED
 ├─ OLED General
 └─ OLED Screens

Save

Generic
 ├─ General
 ├─ Conditions
 └─ Actions

Save

Roller Shutter
 ├─ Motor
 ├─ Buttons
 └─ Calibration

Save

### Avoid

OLED
 ├─ mixed General + Screens settings
 ├─ Save General
 └─ Save Screens

unless technically required.

Rules:

1. Separate configuration by user intent, not by storage structure.
2. Use tabs for distinct tasks and section headers for related settings within a tab.
3. Keep the number of Save buttons to a minimum.
4. Reuse existing grouped-page patterns already present in the project.
5. New configuration features should be placed in the most appropriate existing section before creating a new page.
6. Use `Supla::sendPageTabs()` from `src/src/network/flash_web.h` once per
   tabbed page, as in Lua Scripts and Tools. Mark panels with `data-nx-page`
   and separate multiple tab IDs with spaces. Keep styles and switching
   logic in the shared helper. Default to the first available tab and
   preserve form values without submitting or reloading the page.
7. Guard each optional tab and its panel with the same feature flag.
   Keep independent actions such as JSON import, JSON export, backup and
   firmware update in separate tabs with their own controls.

## Logging Policy

The project uses the SUPLA logging framework as the single source of diagnostic logging.

Allowed logging APIs:

- SUPLA_LOG_DEBUG(...)
- SUPLA_LOG_INFO(...)
- SUPLA_LOG_WARNING(...)
- SUPLA_LOG_ERROR(...)

Do not introduce new uses of:

- Serial.print(...)
- Serial.println(...)
- Serial.printf(...)

except when Serial is part of the actual communication protocol.

### Required Rules

1. Treat Serial as a transport layer, not a logging mechanism.
2. Diagnostic messages must always use SUPLA_LOG_* macros.

Examples:

```cpp
SUPLA_LOG_DEBUG("Free heap: %u", ESP.getFreeHeap());
SUPLA_LOG_INFO("WiFi connected");
SUPLA_LOG_WARNING("Configuration migration required");
SUPLA_LOG_ERROR("OTA update failed");
```


## Tryb analityczny

### Generowanie changeloga

Na polecenie wygenerowania lub aktualizacji changeloga stosuj
`.codex/changelog.md`. Jest to zadanie redakcyjne z zapisem do `CHANGELOG.md`;
nie uruchamiaj dla niego procedury raportu analitycznego poniżej.
Odczyt historii Git w podanym przez tę procedurę zakresie jest dozwolony.

Jeżeli użytkownik prosi o analizę, audyt, diagnostykę,
analizę git diff lub raport, zastosuj procedurę analityczną
opisaną w `.codex/analyst.md`.

Nie modyfikuj kodu podczas analizy, chyba że użytkownik
wyraźnie o to poprosi.

### Lokalizacja raportow analitycznych

* Wszystkie nowe raporty analityczne Markdown zapisuj w folderze `analiz/`.
* Nie zapisuj plikow `ANALIZA*.md`, `analysis*.md` ani innych raportow w katalogu glownym repozytorium.
* Jezeli procedura z `.codex/analyst.md` wymaga utworzenia raportu, sciezka `analiz/<nazwa_raportu>.md` jest obowiazkowa i ma pierwszenstwo przed przykladowa sciezka bez folderu.
* Przed utworzeniem raportu sprawdz, czy plik o tej nazwie istnieje juz w `analiz/`; kolejne iteracje dopisuj do istniejacego pliku zgodnie z procedura analityczna.

## Shared restart mechanism

* After successfully saving settings that require a device restart, call
  `WebMessage::requireRestart()` from `src/src/html/web_message.h`.
* Prefer calling it only when values actually changed. Do not call it for
  failed validation, failed saves, or settings fully applied at runtime.
* The shared notice and **Restart now** button are rendered by
  `CustomHtmlGenerator` on the home page and custom configuration pages.
  Do not add feature-specific restart buttons or automatic restarts after
  ordinary configuration saves. Do not pass `waitForRestart = true` to
  `WebMessage::success()` when only marking a pending restart: that argument
  starts browser reconnection after an already scheduled restart.
* The pending flag stays in RAM until reboot; do not persist it or clear it
  when rendering a page. Preserve necessary feature-specific runtime guards.
* Zigbee already exposes `ZigbeeBridge::restartRequired()`; the shared notice
  reads it under `SUPLA_ZIGBEE`. Reuse that flag for Zigbee changes.
* The shared button uses the existing authenticated, CSRF-protected POST to
  `/` with `rbt=1`; this path commits configuration and schedules the restart.
* Keep firmware update/recovery and backup restore restart workflows separate
  unless the user explicitly requests changing them.

## Language

Respond in the same language as the user's request.
If the user writes in Polish, respond in Polish.
If the user writes in English, respond in English.
