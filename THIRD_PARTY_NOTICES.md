# Third-party notices

This inventory records the directly bundled libraries inspected on 2026-10-18.
Versions are taken from the local library metadata and do not guarantee that a
vendored copy is identical to the corresponding upstream release. Local
modifications remain part of the source needed for reproducing a firmware.

The project-level GPL grant does not replace the licenses or copyright notices
below. Preserve the original files and supply the required notice texts when
redistributing source or binaries. Follow links to the local copies for the
actual terms and author credits; this table is not a substitute for them.

## Bundled libraries

| Component and upstream | Local version | License evidence | Local notice / source |
| --- | --- | --- | --- |
| [SuplaDevice](https://github.com/SUPLA/supla-device) | 26.8 | GPL-2.0-or-later in inspected source headers; GPLv2 text in LICENSE | [LICENSE](lib/supla-device/LICENSE), [API notice](lib/supla-device/src/SuplaDevice.h); AC SOFTWARE SP. Z O.O. |
| [SuplaDevice for ESP32](https://github.com/SUPLA/supla-device) | [library.properties](lib/supla-device-esp32/library.properties) | GPL-2.0-or-later in inspected source headers | [LICENSE](lib/supla-device-esp32/LICENSE), [API notice](lib/supla-device-esp32/src/SuplaDevice.h), AC SOFTWARE SP. Z O.O. |
| [ACS712](https://github.com/RobTillaart/ACS712) | 0.4.1 | MIT | [LICENSE](lib/ACS712/LICENSE) |
| [Adafruit BMP085/BMP180](https://github.com/adafruit/Adafruit-BMP085-Library) | 1.2.4 | BSD notice in source; exact BSD variant is not specified locally | [source notice](lib/Adafruit-BMP085/Adafruit_BMP085.cpp), [header](lib/Adafruit-BMP085/Adafruit_BMP085.h); Limor Fried/Ladyada, Samy Kamkar |
| [Adafruit AHTX0](https://github.com/adafruit/Adafruit_AHTX0) | 2.0.6 | BSD-3-Clause | [license.txt](lib/Adafruit_AHTX0/license.txt) |
| [Adafruit BME280](https://github.com/adafruit/Adafruit_BME280_Library) | 2.3.0 | BSD-3-Clause | [LICENSE](lib/Adafruit_BME280/LICENSE) |
| [Adafruit BMP280](https://github.com/adafruit/Adafruit_BMP280_Library) | 3.0.0 | MIT | [LICENSE.txt](lib/Adafruit_BMP280/LICENSE.txt) |
| [Adafruit BusIO](https://github.com/adafruit/Adafruit_BusIO) | 1.17.4 | MIT | [LICENSE](lib/Adafruit_BusIO/LICENSE) |
| [Adafruit ST7735 and ST7789 Library](https://github.com/adafruit/Adafruit-ST7735-Library/tree/1.12.0) | 1.12.0; local removal of ST7796S rotation diagnostic serial print | MIT notice in ST7796S source/header; existing notices in other driver sources retained | [ST7796S source](lib/Adafruit%20ST7735%20and%20ST7789%20Library@1.12.0/Adafruit_ST7796S.cpp), [header](lib/Adafruit%20ST7735%20and%20ST7789%20Library@1.12.0/Adafruit_ST7796S.h) |
| [Adafruit INA219](https://github.com/adafruit/Adafruit_INA219) | 1.2.3 | BSD-3-Clause | [license.txt](lib/Adafruit_INA219/license.txt) |
| [Adafruit Unified Sensor](https://github.com/adafruit/Adafruit_Sensor) | 1.1.15 | Apache-2.0 | [LICENSE.txt](lib/Adafruit_Sensor/LICENSE.txt) |
| [DallasTemperature](https://github.com/milesburton/Arduino-Temperature-Control-Library) | 4.0.6 | MIT | [LICENSE](lib/Arduino-Temperature-Control-Library/LICENSE) |
| [BH1750](https://github.com/claws/BH1750) | 1.3.0 | MIT | [LICENSE](lib/BH1750/LICENSE) |
| CSE7766 | No version metadata | Local files contain Xose Perez's 2018 copyright notice, but no complete license grant; see unresolved items below | [header](lib/CSE7766/CSE7766.h), [source](lib/CSE7766/CSE7766.cpp) |
| [DHT sensor library](https://github.com/adafruit/DHT-sensor-library) | 1.4.7 | MIT | [license.txt](lib/DHT-sensor-library/license.txt) |
| [Embedded Template Library ETL](https://github.com/ETLCPP/etl-arduino) | 20.44.2 | MIT | [LICENSE](lib/Embedded_Template_Library_ETL/LICENSE) |
| [ESP_SSLClient](lib/ESP_SSLClient/library.json) | 3.1.4 | MIT | [LICENSE](lib/ESP_SSLClient/LICENSE), [BearSSL notice](lib/ESP_SSLClient/src/bssl/bearssl.h) |
| [ThingPulse SSD1306/SH1106 OLED driver](https://github.com/ThingPulse/esp8266-oled-ssd1306) | 4.6.2 | MIT | [license](lib/esp8266-oled-ssd1306/license); Daniel Eichhorn and Fabrice Weinberg |
| [HLW8012](https://github.com/xoseperez/hlw8012) | 1.1.1 | Source headers declare GPL-3.0-or-later and LICENSE contains GPLv3; library.json instead says LGPL-3.0 | [LICENSE](lib/HLW8012/LICENSE), [source notice](lib/HLW8012/src/HLW8012.h), [metadata](lib/HLW8012/library.json); Xose Perez |
| [MCP23017_RT](https://github.com/RobTillaart/MCP23017_RT) | 0.9.3 | MIT | [LICENSE](lib/MCP23017_RT/LICENSE) |
| [OneWire](https://github.com/PaulStoffregen/OneWire) | 2.3.8 | MIT-style grant and additional original contributor notices in source | [OneWire.cpp](lib/OneWire/OneWire.cpp); Jim Studt, Paul Stoffregen, Dallas Semiconductor and other credited contributors |
| [PCA9685_RT](https://github.com/RobTillaart/PCA9685_RT) | 0.7.4 | MIT | [LICENSE](lib/PCA9685_RT/LICENSE) |
| [PCF8574](https://github.com/RobTillaart/PCF8574) | 0.4.5 | MIT | [LICENSE](lib/PCF8574/LICENSE) |
| [PZEM-004T-v30](https://github.com/mandulaj/PZEM-004T-v30) | 1.2.1 | MIT | [LICENSE](lib/PZEM-004T/LICENSE) |

## Third-party material inside application source

- [Lua 5.5.1](https://www.lua.org/ftp/lua-5.5.1.tar.gz), Lua.org and
  PUC-Rio, MIT. The Lua core and auxiliary library retain the upstream text.
  The C sources use `_impl.h` filenames for conditional inclusion in Arduino builds.
  [Upstream notice](src/src/lua/vendor/lua.h).

- [rc-switch 2.6.4](https://github.com/sui77/rc-switch/tree/2.6.4),
  Suat Özgür and contributors, LGPL-2.1-or-later. The unchanged upstream
  implementation uses the `.inc` extension for conditional inclusion.
  [License](src/src/rf/vendor/LICENSE) and
  [source notice](src/src/rf/vendor/RCSwitch.h).

The following application files retain AC SOFTWARE SP. Z O.O. copyright
notices and GPL-2.0-or-later identifiers:

- `src/src/html/settings_javascript.cpp`
- `src/src/html/settings_hvac.cpp`
- `src/src/html/settings_ethernet.cpp`
- `src/src/html/settings_protocol.cpp`
- `src/src/html/settings_wifi_address.cpp`
- `src/src/html/settings_additional.cpp`
- `src/src/html/settings_wifi.cpp`
- `src/src/html/mqtt_settings_page.cpp`

Their existing notices remain intact. Any other file-level notices also remain
applicable; absence from this list does not remove a notice or establish
project ownership.

## Items requiring provenance or license clarification

- **Block Foundry v1.2** in `examples/lua/p-tft-block-foundry.lua` was adapted
  for NX from a script by Zibi_007 on [the SUPLA forum](https://forum.supla.org/viewtopic.php?p=245183#p245183).
  The supplied script does not specify a redistribution license.

- **Display font and icon data:** `src/src/display/display_common.cpp` embeds
  `ArialMT_Win1250_Plain_10`, `_16`, `_24`; `src/src/display/oled.h` embeds
  measurement icons. These arrays lack a separate origin/license notice.
  The names alone do not
  establish font redistribution rights. Record their actual source, author
  and applicable permissions before publishing an affected display firmware.
  The ThingPulse driver's MIT notice does not by itself establish permission
  for independently supplied or generated font data. No new GPL grant is
  asserted over these assets by the project-level declaration.
- **CSE7766:** the local files do not include a full license grant or version.
  The [Ingeniuske CSE7766 project](https://github.com/ingeniuske/CSE7766) credits
  Xose Perez and Ingeniuske and declares GPLv3 or later. Its relationship to
  the local copy is inferred from the notices and API, not verified by a
  revision match. Confirm the original revision and preserve the applicable
  full notice before distributing a firmware containing the local library.
- **HLW8012:** treat the inspected GPLv3-or-later source grant and GPLv3 text
  as the licensing basis for this inventory; do not rely on the less
  restrictive LGPL metadata string. Resolve the metadata discrepancy for
  release records without silently rewriting third-party files.
- **Adafruit BMP085:** the bundled source says BSD but omits a complete
  standalone BSD text. Establish the precise upstream revision/license and
  include its required notice in release materials. No specific BSD SPDX
  variant is inferred here.

## Frameworks and release-specific dependencies

PlatformIO selects the Arduino frameworks and their SDKs, toolchains and
transitive components. Their versions and license requirements must be
recorded for each actual distributed build, including any bundled binary
components. They are not relicensed by this project. This direct-library
inventory is not a complete software bill of materials or a certification
that every feature combination is ready for redistribution.

`lib/supla-device/extras/esp-idf/esp-modbus/LICENSE` and other component-level
notices also remain applicable if the corresponding extras are included.

For release packaging and the project's default license, see
[LICENSING.md](LICENSING.md).
