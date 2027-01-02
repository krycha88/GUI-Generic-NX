# GUI-Generic-NX user manual

## License

Project-authored code in this revision is licensed under **GPL-3.0-or-later**.
Third-party libraries and embedded assets retain their applicable terms.
See [LICENSING.md](LICENSING.md), the full [LICENSE](LICENSE), and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for scope, component notices,
release requirements and outstanding provenance questions.

## Project support

A compact white support banner with its own typography, an orange BuyCoffee
button and a white PayPal button with an orange border
is shown below device information on the home page and
configuration subpages, without any build flags. It scrolls with
the page. The browser loads only the button addresses from
`https://gui-generic-builder.supla.io/f.php?l`, accepting only HTTPS links to
BuyCoffee or PayPal. Buttons work immediately using built-in donation addresses:
`https://buycoffee.to/gui-generic-and-builder` and
`https://www.paypal.com/paypalme/GUIGenericIBuilder?country.x=PL&locale.x=pl_PL`.
These remain available if fetching fails or no valid link is found.
Short button labels use the built-in
PL/EN translations. Remote HTML and labels are not inserted into the panel.
The device makes no outgoing HTTPS request.
The banner invites users to support development and opens either donation page
in a new tab. Contributions are voluntary; the software remains free.
This feature adds no persistent configuration keys or external scripts or images.

## Si7021 Sonoff TH

Enable `SUPLA_SI7021_SONOFF` under **1WIRE** for the single-wire Sonoff TH
probe. In **GPIO Functions**, assign **Si7021 Sonoff TH** to the probe's
data pin, save and restart. Temperature and humidity share one SUPLA channel.
This option does not support I2C Si7021 modules.

Older NX templates exported DHT22 as GPIO code `1248`. When Si7021 support
is enabled, that code selects the Sonoff probe. Use `1216` for DHT22.

## DS18B20 pairing

With `SUPLA_DS18B20` enabled, assign **DS18x20** to the data pin in
**GPIO Functions**, save and restart. In the hardware menu, open **DS18B20**
and select **Pair a new sensor**. NX searches the configured 1-Wire buses
for up to five seconds and pairs one new sensor. Repeat for each additional sensor.

The page lists each paired sensor by its 1-Wire ROM address, GPIO and SUPLA
channel number. To remove a sensor, delete its channel in SUPLA Cloud.
NX removes the local pairing when it receives the updated channel report.

## WS2812 status LED (ESP32)

Support is enabled by default on ESP32. Assign **Status LED WS2812** to the LED's
data GPIO in **GPIO Functions**. Save and restart using the shared restart
notice. ESP32-C6-DevKitC-1 uses GPIO8; other ESP32 boards can use their
LED's data GPIO. This option requires the Arduino ESP32 core provided by
the project's ESP32 environments and is unavailable on ESP8266.

The LED blinks green at low brightness using the standard SUPLA `StatusLed`
sequences and status LED settings. It controls one WS2812 pixel through
Arduino's `rgbLedWrite()`, without an additional library or configuration
keys. The GPIO assignment uses the existing `ChannelConfig` storage.

## 433 MHz RF buttons

Enable **433 MHz RF receiver** in Builder (`SUPLA_RF433`). For a GPIO
receiver on ESP8266 or ESP32, assign **RF DATA** to the pin wired to the
receiver's digital output. For a Sonoff RF Bridge R2, select the template
matching the radio chip on the board. R2 V1.0 uses EFM8BB1. The white revision
listed as V2.0 or V2.2 uses OB38S003. Both templates assign **RF Sonoff RX** to
GPIO3 and **RF Sonoff TX** to GPIO1. The stock coprocessor communicates on UART0
at 19200 baud, so serial logging and Improv Serial are unavailable with this
assignment. Configure Wi-Fi in NX's web interface.

Open **RF 433 MHz** in the hardware menu. Use its **GPIO Functions**
link to set the receiver pins, then save and restart. Select **Add RF
button**, press the remote button, release it briefly, and press it again.
Enter a name and optionally select a local output under **Local target**.
A press toggles the selected GPIO relay, expander relay or RGBW channel.
Save and restart to apply a changed target. Buttons previously assigned to
groups keep their learned codes and need a local target selected manually.
Use the same RF page to rename or delete learned buttons.

Each saved button has a separate SUPLA Action Trigger channel for a short
press. The RF button name is sent as its channel caption. Adding and
deleting buttons requires a restart to register the updated channel list.
An RF button without a local target still has its Action Trigger channel.

The receiver supports up to 16 fixed-code buttons. Silence between repeat
frames determines when a new press can be recognized. The GPIO interval
depends on pulse timing, with a minimum of 65 ms. Sonoff uses 120 ms between
decoded frames for the same code. The stock Sonoff radio decodes a limited
set of 24-bit fixed-code signals. Two different received codes can occur
for several reasons, including pressing two different buttons.

The versioned `rf433` blob uses one configuration entry. It stores only
saved buttons, with one byte per button for its Action Trigger channel.
One button uses 12–35 bytes, with a 545-byte maximum for 16 buttons.
The NX configuration backup includes the blob when LittleFS stores it
separately.

## I2C sensor selection

Enable the firmware flag for each model you use. Assign **I2C SDA** and
**I2C SCL** in **GPIO Functions**, save and restart after changing pins.
ESP8266 supports one bus. On ESP32 with `SUPLA_SECOND_I2C`, use a separate
pair of pins for group 2. Both buses can use the same address.

1. In **I2C Sensors**, enable a model and save to discover its addresses.
2. Select the bus and address of each sensor you want to use, save and restart.
3. Check the SUPLA channel numbers in brackets. For BMP180, BMP280 and
   BME280 the second number is the pressure channel.

Each bus/address pair can belong to one enabled sensor. Where models share
an address, an ACK alone cannot identify the model. Select the actual model.
A saved selection keeps its channels when the sensor is disconnected.
To move it, update the selection and restart. Previously configured automatic
sensors continue to use startup detection. When adding another sensor of
the same type, keep the original location checked to retain its channels.
Altitude correction is shared by sensors of the same model. OLED uses its
existing single-device switch.

## SHT4x temperature and humidity

Enable `-D SUPLA_SHT4X` for SHT40, SHT41 or SHT45 at `0x44` or `0x45`.
Detection uses ACK. Serial-number identification requires a delayed response.
For two SHT40 probes at `0x44` on an ESP32-DevKitC with ESP32-WROOM-32,
use free pins and a common ground. Example GPIO assignments:

| I2C group | SDA | SCL |
| --- | --- | --- |
| 1 | GPIO21 | GPIO22 |
| 2 | GPIO25 | GPIO26 |

Enable **SHT4x**, save, select **I2C 1 - 0x44** and **I2C 2 - 0x44**,
then save and restart. On ESP8266, two SHT4x probes require different addresses.

The driver starts a high-precision measurement and reads it at least 10 ms
later using `millis()`, without blocking. Both CRCs must pass; humidity is
clamped to 0-100%. Read, CRC or command errors publish unavailable values.
The next standard refresh interval retries on the same bus and address.
Each enabled probe creates one SUPLA temperature and humidity channel. Disabling the flag
removes the driver and UI. No additional library or heater support is added.
Protocol reference: [Sensirion SHT4x driver](https://github.com/Sensirion/embedded-i2c-sht4x).

## I2C sensor templates

NX templates accept the optional `I2C_SENSORS` array. The original form
`["SHT4X",1,40]` selects automatic detection for a single sensor of that type.
The fields are model, enabled (0/1) and SUPLA channel. BMP180, BMP280 and
BME280 also require a pressure channel. Append bus number and decimal address
to select a location. For example, 68 is `0x44` and 118 is `0x76`.

```json
{"I2C_SENSORS":[["SHT4X",1,53,1,68],["SHT4X",1,54,2,68],["BME280",1,55,63,1,118]]}
```

Supported names are `LM75`, `TMP102`, `VL53L0X`, `BMP280`, `BMP180`, `BME280`,
`SHT4X`, `SHT3X`, `AHT10`, `BH1750`, `INA219` and `OLED`. Enable each
corresponding flag. OLED uses `["OLED",1,255]`. Each selected bus requires
a complete SDA/SCL pair in `GPIO`. Repeated sensor types require explicit,
distinct locations. Export includes disabled records. Import rejects invalid
locations, duplicate channels and excess records. An empty array or an omitted
field clears sensor assignments. This extension cannot be combined with
`EXPANDERS`.

Each selection uses one existing four-byte record in the `cfg` blob inside
`/supla-dev.cfg`. Its enable byte also holds the selected location index.
The 8 records on ESP8266 and 16 on ESP32 occupy 32 and 64 bytes respectively,
including OLED. No new keys or backup paths are needed.

## SHT3x temperature and humidity

Enable `-D SUPLA_SHT3X` for SHT30, SHT31 or SHT35. Assign **I2C SDA**
and **I2C SCL** in **GPIO Functions**, enable **SHT3x** in **I2C Sensors**,
save, select the desired locations and restart. Detection checks `0x44`
and `0x45`. A status response with valid CRC confirms the SHT3x protocol.
Each sensor creates a SUPLA temperature and humidity channel.

The local SuplaDevice `ThermHygroMeter` wrapper uses nonblocking periodic
measurements, validates both CRCs and publishes at the standard refresh
interval. After four failed reads it reports unavailable and retries
initialization on the same bus and address. Disabling `SUPLA_SHT3X`
removes its driver, detection and UI. No additional library is required.
Protocol reference: [Sensirion SHT3x driver](https://github.com/Sensirion/embedded-i2c-sht3x).

## AHT10 temperature and humidity

Enable `-D SUPLA_AHT10`; SuplaDevice uses the `Adafruit AHTX0` library.
Connect VCC to 3.3 V, GND to ground, and SDA/SCL to GPIOs assigned as
**I2C SDA** and **I2C SCL** in **GPIO Functions**. Enable **AHT10** in
**I2C Sensors**, save, select each bus with a sensor at `0x38`, save and
restart. Each sensor creates one SUPLA temperature and humidity channel.

## BME280 and BMP280 altitude correction

Enable `SUPLA_BME280` or `SUPLA_BMP280` to show the corresponding
altitude field in **I2C Sensors**. Enter the sensor installation altitude in
whole metres above sea level (-500 to 9000), save and restart. The sensor
pressure reading is then reduced to sea level. Leave the field empty to disable
correction; zero enables correction at sea level. Existing configurations keep
uncorrected pressure until an altitude is entered.

The optional value uses one `int32` key (`bme_alt` or `bmp_alt`) in `/supla-dev.cfg`, included
in configuration backup and restore. Empty values remove the key. Maximum
additional serialized storage is 22 bytes per sensor (44 bytes and two keys with both configured); no sensor arrays grow.
A blob offers no saving for this single scalar value.

## Sonoff WTS01 and THR316D

Enable `SUPLA_WTS01` for ESP32. Import **Sonoff THR316D (WTS01)** from
`template_boards.json` or assign **WTS01 RX** to GPIO25 and **WTS01 Power** to
GPIO27 in **GPIO Parameters**. The template also assigns the two relays, button
and LEDs. Enable `SUPLA_TM1621` and import **Sonoff THR316D (WTS01 and LCD)**
to show the WTS01 temperature in °C on the upper
row of the built-in LCD. The lower row stays blank with this probe.

WTS01 sends temperature on UART at 9600 baud (8N1). One probe creates one
SUPLA temperature channel. The reading becomes unavailable after five seconds
without a valid frame. The sensor uses the existing hardware UART and cannot
share it with another configured consumer. A second WTS01 needs a separate
receiver, for example another ESP32 running NX. A passive RJ9 splitter cannot
separate readings from two WTS01 probes.

On a generic ESP32 with an independently powered WTS01 assign only **WTS01 RX**.
**WTS01 Power** is for the module's sensor supply output. Both assignments use
existing GPIO slots without adding stored keys or serialized bytes.

## Sonoff POWR316D and the TM1621 LCD

On ESP32, enable `SUPLA_TM1621` and `SUPLA_CSE7766`, then import
**Sonoff POW Elite (POWR316D)**. Enable the relay and button options to use those
parts of the profile. When the on-board meter reports voltage or current, the
LCD alternates imported energy with active power (kWh and W) and voltage with
current (V and A). Both Sonoff profiles assign the four
LCD pins in GPIO Parameters. For an existing THR316D configuration, set
CS=17, WR=18, RD=23 and DAT=5 there and restart to keep your channel assignments.
POWR316D uses CS=25, WR=27, RD=26 and DAT=14. Dashes indicate an unavailable
reading or a value outside the four-digit range.

To calibrate active power, connect a stable load and enter the reference wattmeter
reading in **Calibrate Energy**. The CSE7759B uses the CSE7766 UART driver
with RX on GPIO16. The meter saves the power multiplier and restores it at startup.

The LCD also lists SUPLA measurement channels by channel number, including
sources from `SUPLA_DIRECT_LINKS`. Temperature appears on top in °C and humidity
on the bottom in %RH. Pressure, distance, depth, general-purpose measurements and
impulse-counter values appear on top in the source's units.

For additional electricity meters, screens cycle through each supported phase
in order. Each phase can display kWh/W, V/A, reactive power (var) above apparent
power (VA), and power factor as a percentage. The LCD has symbols for kWh/W
and V/A. Other readings use digits alone. When additional readings are available,
the LCD advances to the next screen every 10 seconds.

## TMP102 temperature sensor

Enable `SUPLA_TMP102` and assign **I2C SDA** and **I2C SCL**. Connect ADD0 to
GND, VDD, SDA or SCL to select 0x48, 0x49, 0x4A or 0x4B, respectively.
In **I2C Sensors**, enable **TMP102** and save to discover available sensors.
Select the addresses you want to add, save again and restart.
You can use up to four addresses per bus and use the same
address on I2C 1 and I2C 2 when `SUPLA_SECOND_I2C` is enabled. Each confirmed
bus and address keeps its own SUPLA channel when the sensor is disconnected.
Detection checks the configuration register for
TMP102-compatible values. The chip has no unique model ID. Read errors report
temperature as unavailable and the next scheduled read retries on the same
bus and address. Update the selection after moving a sensor to a different
bus or address. Full configuration backup preserves these assignments.
NX templates accept automatic and fixed `TMP102` locations.

## MB85RC64TA FRAM

Enable `SUPLA_MB85RC64TA` in **EEPROM / FRAM**, assign **I2C SDA** and
**I2C SCL** for I2C 1 in **GPIO Parameters**, and restart. Power the chip
from 3.3 V and connect WP to GND. A2–A0 select the address (0x50–0x57).
The first chip with a matching device ID provides 8 KiB for runtime state,
saved on a five-second interval. Without a matching chip at startup, the
device uses its internal EEPROM. Each medium keeps its own state, so only
the selected medium supplies state at boot. Configuration stays in LittleFS.

## DS1307 real-time clock

Enable `SUPLA_DS1307` in the builder's **RTC clocks** section. Assign **I2C SDA**
and **I2C SCL** for I2C 1 in **GPIO Parameters** and restart. DS1307 uses address
`0x68` and requires a 100 kHz bus. Power the DS1307 from 5 V and make sure the
ESP-side SDA and SCL are pulled up to 3.3 V. Use a level shifter if the module
pulls either line up to 5 V.

The battery-backed clock supplies the device time at startup. SUPLA time
synchronization updates the RTC and starts a stopped oscillator. With the RTC
absent or its time invalid, the device waits for time synchronization as usual.
Open **Hardware → I2C Diagnostics** to see whether the RTC supplied the startup
time, is waiting for time, or received an update from SUPLA.
Reserve `0x68` for the DS1307 on I2C 1. The chip has no model ID register.
The RTC uses the device clock, with zero new channels, configuration keys or
serialized bytes.

## Home page channel readings

The home page always displays the table of configured SuplaDevice channels.
It refreshes every two seconds while the page is visible, using the
existing HTTP authentication. Values come directly from SuplaDevice channels,
including electricity meter measurements and HVAC state and setpoints.
Offline channels show Unavailable. Action triggers have no continuous reading;
unrecognized channel types are identified as unsupported. General purpose
values are displayed without a unit. No persistent configuration is added.
Only channel types created by this project are supported. Rendering is compiled
with the existing `SUPLA_*` flags for their producers, including `SUPLA_ZIGBEE`.
General purpose measurements require `SUPLA_BH1750`, `SUPLA_ACS758` or
`SUPLA_ZIGBEE`; binary sensors require `SUPLA_LIMIT_SWITCH` or `SUPLA_ZIGBEE`.
Wind, rain, weight, distance, impulse counters, valves and containers are excluded.

## Separate WWW settings pages

GPIO Functions provides direct links from saved GPIO assignments to the
corresponding GPIO section in I/O Parameters. Links are available for functions
with electrical settings on that page: relay, LED, status LED, binary sensor,
HVAC output and roller shutter motor, according to enabled firmware features.
Save GPIO changes before following a link. No configuration storage is added.

The home page groups the menu into Hardware (GPIO, I/O,
I2C Sensors, HVAC, OLED and optional I/O Expanders), Integrations (optional
MQTT and Zigbee), and System (Connectivity, Tools, Change Password, Restart and Logout).
Only existing feature entries are displayed. The menu uses two columns on
desktop and one on phones; groups never collapse during navigation.
Existing forms, URLs, POST actions and configuration names are preserved.
Forms open at their existing URLs.
Groups and links are generated directly in C++ using registered page URLs;
menu grouping does not require JavaScript. No persistent configuration is added.

The builder's **Integrations** section groups `SUPLA_MQTT_SETTINGS` and
`SUPLA_ZIGBEE`. `SUPLA_MQTT_SETTINGS` enables the MQTT protocol
and **MQTT Settings** at `/mqtt` with its menu link (enabled by default).
The device connects to the configured broker over TCP or TLS, publishes
channel states, accepts commands and sends Home Assistant discovery. The
connection state is shown in LAST STATE on the home page.

On ESP32 MQTT can run together with SUPLA. TLS without a custom CA uses the
ESP certificate bundle. TLS with broker certificate verification set to NO is
not supported by the ESP32 Arduino core; the device reports it in LAST STATE
and does not connect.

On ESP8266 only one protocol runs at a time: enabling MQTT on `/mqtt` disables
SUPLA and enabling SUPLA on `/connectivity` disables MQTT. QoS 2 is sent as QoS 1.
MQTT adds about 39 kB of flash and 6 kB of RAM on ESP8266.
TLS needs about 16 kB of free memory; with many other options enabled there may
not be enough, and LAST STATE then shows "MQTT: not enough memory for TLS".
There is no certificate bundle, so TLS with verification needs the broker CA
pasted on `/mqtt`, and the broker has to be set by a host name that is in its
certificate (an IP address is not matched). Verification set to NO works.

Without this flag, the MQTT page and protocol are excluded.

With the existing `SUPLA_I2C` capability enabled, **Hardware → I2C Diagnostics**
opens `/i2c-diagnostics` with the running SDA/SCL GPIO assignments and **Scan I2C**.
Clicking the button probes non-reserved addresses `0x08`–`0x77` on the existing
primary `Wire` bus, one authenticated, CSRF-protected request per address.
With `SUPLA_SECOND_I2C`, one click scans both configured buses in sequence.
Results and device counts are shown separately for **I2C 1** and **I2C 2**.
Only buses with configured SDA/SCL pins are scanned. I2C 2 uses `Wire1`
and is initialized from its existing GPIO assignments if needed.
Normal processing continues between probes; each transaction uses SUPLA's
existing timer access mutex. JavaScript is required. Results and their count
exist only in the browser; detected configured sensors and expanders on the
scanned bus supply names,
otherwise **Unknown** is shown. Bus errors stop the scan and display an error.
No GPIO assignments, persistent configuration or periodic scanning is changed.

Automatic detection at startup prefers the first match on I2C 1, followed by I2C 2
when `SUPLA_SECOND_I2C` is enabled. BME280/BMP280 check chip IDs at `0x76`
and `0x77`; BMP180 checks its chip ID at `0x77`. BH1750 also accepts `0x5C`.
Other sensors use their listed address; an address acknowledgement alone does
not identify their model, so enable only the matching sensor type.
**I2C Sensors** shows the detected address, bus and SUPLA channel (`[53]`
means channel 53). Saved locations that fail detection are marked
**Unavailable**. OLED automatically checks `0x3C` and `0x3D`; manual bus
selection is removed and its previously stored value is ignored. The display
controller type (SSD1306/SH1106) still needs to be selected manually.
Detection uses RAM only (two bytes per supported list entry), adds no
persistent keys or serialized configuration and does not reserve unused slots.

Open **System → Connectivity** (`/connectivity`) for Wi-Fi and SUPLA.
ESP32 builds with `SUPLA_LAN_W5500` or `SUPLA_LAN_RMII` also show an Ethernet tab.
One SAVE button applies the settings on all connectivity tabs.
The **Network services** tab controls the local web server and optional Wake-on-LAN.
Other settings pages include `/mqtt`, `/io-parameters`, `/gpio`, and `/hvac` (with `SUPLA_HVAC`).
Each settings form has one SAVE button and saves only its own controls.
Saving General, Connectivity or MQTT settings shows a
shared restart notice with a **Restart now** button. These pages request a
restart on every successful save, including unchanged values. GPIO changes
also request a restart instead of automatically restarting the device.
The notice stays visible on the home page and configuration pages until reboot;
its state uses RAM only. HVAC saves do not request a restart. Other custom
save handlers can request the same notice with `WebMessage::requireRestart()`.
Zigbee changes reuse the bridge's restart-required flag and the shared button.
Adding Zigbee devices and saving local bindings no longer restart automatically.
Expander configuration saves and JSON imports also show the shared notice
instead of restarting automatically. After a JSON import, another import remains
blocked until restart, as before.
Virtual relay saves also use the shared notice instead of an automatic restart.
Direct Links saves, distance sensor settings, I2C sensor enable/disable changes
and BME280 altitude correction changes request the same restart button.
With `SUPLA_DIRECT_LINKS`, Direct Links also supports General purpose measurement.
Select this measurement type to read the numeric `value` field (including negative
values) from a JSON response with `connected: true`. The result is exposed as a
SUPLA general purpose measurement channel. Missing, null or non-finite values
are rejected. This uses the existing Direct Links settings blob and channel range.
Select **Impulse counter** to read the source's numeric `calculatedValue` as a
SUPLA general purpose measurement. Both general measurements and impulse counters
read the optional root-level JSON `unit` into the channel's runtime unit, which
OLED and TFT display with the value. Units support up to 14 UTF-8 bytes; missing
`unit` preserves the channel's existing unit, while null or an empty string clears
it. This update does not request configuration writes. The raw impulse count is
not exported. This uses `SUPLA_DIRECT_LINKS` and the existing settings format.

On ESP32 boards, enable the optional `SUPLA_SUPLAN` flag to use **Integrations →
SupLAN** (`/suplan`). SupLAN requires TLS and SUPLA protocol version 30 or later.
Enter the global ChannelId from SUPLA Cloud and approve the access request in
Cloud. Configure up to eight links. A remote temperature can control a local
relay using two thresholds, a remote click can toggle a local relay, and a
local relay can control a remote relay. For a temperature reading without
relay control, leave the relay unassigned. The **via server** mode requires
a server connection. Save changes and use the shared restart button to apply them.

Distance sensor pages conservatively request a restart on each successful form
save, including saves that only change a correction applied at runtime.
On `/hvac`, select a thermostat by channel number; SAVE updates only that
thermostat. The Wi-Fi tab includes the device name. GPIO Functions has its own
page at `/gpio`. In **I/O Parameters**, **Additional** controls the status LED.
With `SUPLA_BUTTON`, **Buttons** groups the multiclick interval, hold time and
configuration mode gesture. These settings keep their existing storage format.

With `SUPLA_RELAY`, setting a physical relay to **Light switch** or **Staircase
timer** in SUPLA Cloud enables light source lifespan and operating time for
that channel. Set the rated lifespan or reset the counter in SUPLA when
replacing a lamp. Other functions pause counting. Virtual relays and button
locks are excluded. The device saves changed counters every 30 minutes and
before a software restart. A power cut can lose the time since the last save.

With `SUPLA_BUTTON` and `SUPLA_RELAY`, select **Staircase timer** under
**Button Parameters → Function** for a momentary GPIO button. Both gestures
control all GPIO relays in the same group, so group only staircase lights
with this button. Save and restart. A click toggles the light using the timer
configured in SUPLA Cloud. Hold for 2 seconds to keep it on until the next
click. This button no longer enters configuration mode.

With `SUPLA_BUTTON_LOCK` and `SUPLA_BUTTON`, **I/O Parameters → Buttons**
offers three **Momentary button lock** modes. **No** is the default.
**All grouped buttons** keeps the previous behavior for existing installations.
For **Selected only**, set **Lock in “Selected only” mode** to **Yes** on each
button you want to lock. GPIO buttons are under **Device groups**, resistor
ladder buttons under **Additional**, and expander buttons under **I/O Expanders
→ Buttons**. Save and restart to apply changes. The selection follows SUPLA
channel numbers. If you reassign a channel to another button, review its
lock setting.

SUPLA adds one **Power switch** per group containing at least one eligible
button. ON locks the included buttons and their setup gestures. OFF unlocks
them. Other buttons in the same group still work. Only standard momentary
buttons in numbered groups are eligible. The switch restores its last saved
state after a restart. Relays and dimmers remain controllable from the app.

The views are in `src/src/html/settings_*.cpp`. They reuse library configuration
handlers and the existing Wi-Fi scan cache. Forms require authentication
according to the existing server rules and a valid CSRF token. The former
`SUPLA_SETTINGS_PAGES` switch and legacy layout branches have been removed.
The pre-build script `scripts/patch_supla_device.py` remains required: the three
patches in `patches/` now disable the replaced library HTML unconditionally.

### Restoring the previous interface

Keep this migration as a separate commit. To restore the previous version,
run `git revert <migration-commit>` with a clean working tree. The migration
includes the project views, PlatformIO flags, patches and their tracked
`lib/supla-device` targets, so reverting it restores these files together.
Do not revert only `platformio.ini` or only the patch files. Reverting the
migration restores the switch with its previous enabled default; remove
`-D SUPLA_SETTINGS_PAGES` afterwards if you want the legacy interface.

If the library was replaced or patched separately after the migration,
restore the affected files to the matching reverted commit before building.
Preserve any independent library edits first. Do not apply the old patches
on top of the new patch state. For an external clean library copy, use the
patches from the selected project revision in this order: settings-pages,
unused-html, beta-html; undo them in reverse order. The pre-build script
checks the selected patches and refuses incompatible library states.
Firmware already running on the device changes only after rebuilding and
uploading the restored version; no configuration format migration is needed.

With `SUPLA_OLED`, the OLED bus and address are detected at startup.
Configure SDA/SCL in GPIO Functions and restart. With `SUPLA_SECOND_I2C`,
OLED can also use I2C 2 independently of whether I2C 1 is configured.
For boneIO v0.6, configure I2C 2 with SDA GPIO17 and SCL GPIO33 and select
the SH1106 1.3 display type. No manual bus selection is needed.
The existing OLED blob format is preserved; its legacy bus-selection bit is ignored.
The existing `/supla/oledConfig` backup/restore path remains unchanged.

**OLED General** provides **OLED Minus**, **OLED Plus** and **OLED Menu / OK**
button selectors. Each selected button also wakes the display and resets the
backlight timeout. OLED ignores panel actions in configuration mode. These edit the same per-button functions shown in
**I/O Parameters**, including resistor ladders, or in **I/O Expanders**.
There is no second copy of the assignments in the OLED blob. Selecting None
clears that function; selecting another button releases existing assignments
of the same function. A button has one panel function, so use distinct buttons
for Minus, Plus and Menu / OK. As with other button changes, save and restart.
Menu / OK uses a 1-second hold; Minus/Plus repeat while held.
Expander JSON accepts button_function 6 (Minus), 7 (Plus), and 8 (Menu / OK)
with `SUPLA_OLED`. Export preserves the function in flags, using bits 3?5 and
bit 7 for the high function bit; bit 6 remains configuration-mode access.
Existing functions 0?7 retain their encoding. No new keys or larger records are
introduced: OLED remains 264 bytes, native button and variable-length ladder
records retain their existing sizes, and each expander pin remains 6 bytes.
Existing backup/restore paths cover all three storage models.

## OLED channel visibility

With `SUPLA_OLED`, open **OLED > OLED Screens** in the device web
configuration. **Channel view** selects **Detailed** (the existing view,
default) or **Overview**. Overview starts with a **SUPLA** network page showing
the IP address of the first ready network interface and its Wi-Fi/LAN label,
followed by separate output and input grids. Page-indicator dots are hidden
on the network page and the OUT/IN grids to prevent overlap;
filled cells mean active. Relay labels use expander device groups when assigned;
input labels follow runtime input order, including button and binary channels.
The boneIO PP configuration therefore shows IN1?IN35 followed by its enclosure
button. Output cells follow runtime order, which can differ from group order.
The 128x64 displays show 32 cells per page; the 64x48 display shows 12.
The existing eight configurable positions limit the number of grid pages;
configured measurement and thermostat screens follow the grids within the
existing total frame limit. Grid pages omit the usual overlays for readability.
Button states use cached runtime readings and do not add I2C polling.
Screens created for configured channels are listed, up to eight configurable positions, even without an OLED configured
or connected. Hidden screens remain listed
so they can be enabled again. Each screen groups its description
with a **Show / Hide** selector. Click **Save**, wait at least one second
for storage, and restart the device. Temperature and humidity screens from
one sensor can be hidden independently. Measurements and SUPLA reporting
continue. Descriptions and visibility are assigned to screen positions, not
sensor channels. After adding or removing sensors or HVAC, or changing their
order, check the channel labels in this page and manually correct descriptions
and Show / Hide settings. Settings can apply to a different reading until corrected.
Thermostats coexist with all supported sensor screens, including Tank Level;
their thermometer channels also retain independent temperature screens.
Any screens beyond the eight configurable positions remain visible.

All screens are visible by default. Visibility uses a one-byte bitmap in
`oledConfig` (264 bytes total, including the channel-view setting).
There are no additional configuration keys. The channel-view setting adds one byte of RAM;
the grid type and offset add two bytes per runtime frame. The bitmap adds one byte of RAM;
the positional index adds one byte per runtime frame. Both one configured screen
and eight screens use the same single blob, reusing existing fixed description
storage. A variable-length encoding would not reduce the one-byte bitmap.
Backup and restore use the existing `/supla/oledConfig` path. Only the current
264-byte blob is accepted; older formats must be configured again.
One screen and the maximum
screen count still use one existing blob. Appending one byte avoids another key
and preserves the existing description layout.

## TFT ILI9341 / ST7796 / ST7789 SPI (ESP32)

For the ESP32-2432S028R CYD v3 (dual USB), select **TFT ST7789 — SPI (CYD v3)**,
save and restart. This uses the existing `SUPLA_TFT_ILI9341` flag and bundled
Adafruit library: 240×320, SPI mode 3, 20 MHz, BGR colors, inversion off.
In GPIO Parameters assign SPI MOSI=13, SPI SCK=14, TFT CS=15, TFT DC=2 and
TFT BL=21; leave TFT RESET unassigned (connected to the board reset).
For the onboard XPT2046 assign Touch MOSI=32, Touch SCK=25, SPI MISO=39,
Touch CS=33 and optionally Touch IRQ=36. Enable touch, save and restart.
Both Touch MOSI and Touch SCK select a separate HSPI bus on the original ESP32;
leaving both unassigned preserves the shared display/touch SPI bus.
One missing pin, duplicate roles, invalid pins and GPIO conflicts are rejected.
The separate bus is not enabled on other ESP32 variants. Existing touch
calibration and rotation settings apply; check alignment on the actual panel.
No keys, blob bytes or buffers are added: ST7789 uses value 6 in the existing
display type field. Existing values and backup/restore remain unchanged;
ESP8266 storage and RAM are unaffected. Check colors and orientation on hardware.

Select **TFT ST7796 — SPI** for a 4-inch 320×480 ST7796/ST7796S SPI
module, save and restart. The existing `SUPLA_TFT_ILI9341` flag enables all three
controllers. GPIO Parameters, screen layouts, thermostat, brightness and touch
settings are shared; ST7796 uses the full 320×480 area (480×320 in landscape).
**Invert colors** is available for ST7796 modules. It defaults to **No**.
Save and restart to apply the selected mode.
Touch support remains XPT2046 over SPI; capacitive I2C touch controllers and
parallel display modules are not supported by this option. The SPI driver uses
BGR color order and 20 MHz. Module-specific colors, orientation and touch
calibration must be checked on the hardware.
The drawing scratch buffer grows from 1200 to 4800 bytes on ESP32, while
ILI9341 keeps its existing drawing limit. The scanline buffer grows from 640
to 960 stack bytes. The thermostat arc scanline buffer also grows from 416
to 640 stack bytes.
No configuration keys or blob bytes are added: the existing
display type field stores ST7796 as 5, preserving earlier values and backup.

Connection indicator in TFT General is enabled by default. The top bar shows
Wi-Fi signal bars (green when connected, crossed out when disconnected) and an
S indicator (green when SUPLA is registered and ready, red otherwise). It can be
disabled independently of the clock and screen number; with all three disabled
no bar space is reserved.

**Show screen number** in TFT General is disabled by default. When enabled, the
top bar shows the current page and total (for example, 2/5), following the same
order and Show/Hide settings as manual and automatic page switching. A Custom
Screen counts as one page. A single page shows 1/1; no available pages hide the
counter. The counter does not change screen identifiers or ordering.

With a valid GPIO Parameters assignment for **TFT BL**, TFT General also exposes
**Idle brightness [%]**. It uses the existing **Backlight time (s)** timeout and
normal **Brightness [%]** (0–100%). Both TFT brightness fields use percentages;
the existing stored brightness remains 0–255 and is converted for the GUI.
Idle brightness defaults to 0% (backlight off), is
limited to normal brightness, and dims through PWM on TFT BL. A timeout of zero
disables the idle transition. User input restores normal brightness; the first
press or touch while idle only wakes the display. Data refresh and automatic
page switching do not wake it. Without TFT BL the idle brightness setting is
hidden and the previous display-off behavior remains available. The ILI9341
driver does not provide adjustable backlight brightness without that GPIO.

Screen order in TFT Screens accepts screen numbers separated by commas, such as
3,1,2. Listed screens appear first; unlisted screens keep their default order.
Hidden screens remain hidden, and their names keep their original assignments.
Use 11 for the optional clock tile. Empty input restores default ordering.
Changes apply after saving without restart. Numbers identify the existing screen
slots, not SUPLA channel numbers; changing the channel configuration can change
the meaning of those slots. Settings and custom order share the existing variable-length
tftConfig blob: the existing 2-byte header and variable-length page/order and
name data are preserved. Idle brightness and screen numbering share one optional
byte at the end, marked by bit 6 of the stored rotation byte. Default settings
add no bytes; older blobs load with both options disabled. No new configuration
keys are created. The maximum supported blob grows by one byte to 3334 bytes
regardless of the number of configured pages; backup and restore use the existing
`/supla/tftConfig` path. These options are guarded by `SUPLA_TFT_ILI9341` and do
not change OLED operation.

TFT General provides Clock: Off (default), Tile, or Fixed top bar. It uses the
existing SuplaDevice clock and displays HH:MM, or --:-- until time is available.
The clock tile is appended after visible channel screens without replacing them
or adding a SUPLA channel. The fixed 24-pixel top bar remains above measurements
and menus. Clock mode changes apply after saving, without a restart; the bar
redraws when the minute changes. Time synchronization follows SuplaDevice settings.

In TFT General, Layout selects one large tile, two tiles stacked vertically,
or four tiles in a 2 x 2 grid (default). Layout changes apply after saving,
once the current display transfer finishes. Orientation changes require a restart.
Navigation follows the selected page size; HVAC and menus keep their own layout.

The TFT page editor also offers **List - 8 rows**, with measurements, relay/binary
states, clocks and a compact thermostat reading mixed on the same page. Each
configured source occupies one row. The limits remain 32 pages and 32 assigned
sources in total, including hidden pages. The existing one-, two- and four-tile
layouts remain available.

For a three-phase meter, including one connected through a Direct Link, select
**Power (L1 + L2 + L3)** in the TFT page editor (`SUPLA_TFT_ILI9341`) to show
total active power in watts on one tile. **Power** keeps the three phase
readings separate. You can place both on the same page.

**TFT pages from Lua**

On ESP32 with `SUPLA_LUA` and `SUPLA_TFT_ILI9341`, run a script in **Lua Scripts**.
The device appends its pages after the native screens in declaration order.
Use the normal screen navigation to reach them. The script's page numbers
(1–32) are local identifiers. Stopping or replacing the script removes its
pages. The web layouts and saved TFT configuration stay unchanged.

Declare up to four pages with `nx.tft_page(page, title)` and four tiles in
total with `nx.tft_tile(id, page, slot, title, icon)` at startup. A tile
also creates its page if needed. The highest slot used selects one tile,
two tiles, four tiles or an eight-row list. Use unique IDs and positions.
The optional icon is `none`, `temperature`, `humidity`, `light` or `power`.
Register `nx.on_tap(id, callback)` after declaring the tile. A mint outline
or a stripe on a list row marks a tap handler. Touch must be enabled.

`nx.tft_set(id, value, unit, style)` accepts a number, short text or `nil`
for missing data. Unit and style are optional. Styles are `normal`, `ok`,
`info`, `warn`, `alert` and `offline`. Maximum UTF-8 lengths in bytes are
15 for the ID, 31 each for title and text, and 11 for the unit. Use
`if nx.tft_tile then ... end` around TFT calls in portable scripts.

With `SUPLA_LUA` and `SUPLA_TFT_ILI9341`, graphical Lua scripts can use up to
16 KiB of source. ESP32-C6 allocates Lua memory on demand from internal RAM,
up to 160 KiB, keeping a 12 KiB reserve for firmware. Startup can fail if
free RAM is insufficient. Other ESP32 targets require at least 160 KiB of
free PSRAM for this mode. Paste only the Lua
code into **Lua Scripts**. Enable touch and swipes in TFT settings. Set the
automatic page interval to zero to keep the page on screen.

The NX Lua API supports one graphical page with up to 12 text or
color table blocks and 128 cells in total. Declare it at startup with
`nx.tft_page(page, layout)` and select it with `nx.tft_show(page)`.
Update blocks with `nx.tft_set(page, id, data)` and the title with
`nx.tft_title(page, text, color)`. Text uses the NX fonts with simplified
arrow symbols. Register `nx.on_tap(page, callback)` for taps and holds
and `nx.on_swipe(page, callback)` for four directions. Swipe on the
header to navigate between pages. `nx.after(ms, callback)` returns a
timer ID for `nx.cancel(id)`. The named form `nx.after(id, ms, callback)`
still returns a boolean. `nx.storage.set(key, value)` queues a
single signed 32-bit integer for automatic saving. A different key
replaces that entry. Read it with `nx.storage.get(key, default)`.

- [H · Living room](examples/lua/h-tft-salon.lua) changes the reading's color when tapped.
- [I · Boiler room](examples/lua/i-tft-kotlownia.lua) shows four tiles. Tap the pump to toggle its displayed state.
- [J · Energy](examples/lua/j-tft-energia.lua) switches between daytime export and nighttime import when you tap PV production.
- [K · Temperature](examples/lua/k-tft-temperatura.lua) uses a real sensor. Replace its channel number and token in `nx.bind` with the values from **Channels**.
- [N · Home](examples/lua/n-tft-dom.lua) defines the labels, temperature thresholds and simulated light switch in Lua.
- [P · Block Foundry](examples/lua/p-tft-block-foundry.lua) is a falling-block game for the ESP32-C6. Enable TFT touch and swipes to play.

**Weather from Lua**

Use a separate script page for weather. Paste [L · Offline weather](examples/lua/l-tft-pogoda-offline.lua)
into **Lua Scripts** to preview current conditions and four forecast days.
For live forecasts, use [M · Open-Meteo](examples/lua/m-tft-open-meteo.lua).
Set the city, latitude and longitude before running it. It sends the coordinates to the
[Open-Meteo Forecast API](https://open-meteo.com/en/docs). After updating the
display, the script waits 30 minutes. If a request cannot start, fails or
returns unusable data, the script retries after one minute. It uses one timer
and the script's single `nx.on_start` callback. When combining scripts, call
`refresh()` from the existing startup callback. The example uses the
[free API for non-commercial use](https://open-meteo.com/en/terms).

For live data, declare the page at startup and call `nx.tft_weather(page, data)`
after each successful update from your provider, e.g. via `nx.http` and
`nx.json_decode`. Follow the field names in example L. Use °C (−100 to 100),
humidity in percent (0–100), wind in km/h (0–500), and icons `sun`, `partly`,
`cloud`, `rain`, `snow`, `storm` or `fog`. City and day labels allow 31 and
8 UTF-8 bytes respectively. One weather page is supported per script. The
age in minutes turns amber after an hour.

For a binary source in **TFT Pages**, select a tile icon: **Contact** (default),
**Door**, **Window**, **Bell**, or **Mailbox**. The setting applies to tiles and eight-row
lists. It is stored in unused bits of the existing source record in
`/supla/tftConfig`, so it adds no keys or bytes and older configurations keep
the default icon. Older firmware cannot read pages saved with a custom icon.

With `SUPLA_HVAC`, TFT General includes **Room thermostat - Menu** (hidden by
default). It shows the bottom icon bar on a single-tile thermostat screen and
applies after saving without a restart. The icons are visual; control uses the
existing hardware buttons. The option uses a spare bit in the existing tftConfig
header, without additional storage keys or bytes.

TFT also displays relay states (ON/OFF) and binary input states (ACTIVE/INACTIVE).
State screens follow measurement screens within the existing ten-screen limit;
their icons change with the reported channel state. This does not add relay control.

`SUPLA_OLED` enables OLED and `SUPLA_TFT_ILI9341` independently enables TFT.
Either flag enables the shared configuration, channel data and panel buttons;
TFT does not require `SUPLA_OLED` or the OLED driver libraries. The
`GUI-Generic-NX-ESP32` and `GUI-Generic-NX-ESP32C6-ZIGBEE-8MB-OTA`
environments declare Adafruit ILI9341 1.6.2 (with Adafruit GFX and BusIO).
The complete Adafruit ST7735 and ST7789 Library 1.12.0, including ST7796S,
is bundled in `lib/Adafruit ST7735 and ST7789 Library@1.12.0`.
Its diagnostic serial print in ST7796S rotation handling is removed locally.
XPT2046 touch is included under `SUPLA_TFT_ILI9341`, disabled at runtime by
default, and needs no extra touch library or compile-time flag. When disabling TFT in
these environments, remove its flag and its ILI9341 dependency together.
If both touch axes are reversed, enable **Rotate touch by 180 degrees** in
the TFT touch settings, save and restart. Leave it disabled for panels that
already work correctly. The option uses a spare bit in the existing `tftConfig`
blob and does not add storage keys or increase its size.

In **GPIO Parameters**, assign **SPI MOSI**, **SPI SCK**, **TFT CS**, **TFT DC**,
**TFT RST** and optionally **TFT BL** to unused output pins. Leave BL unassigned
to keep it unmanaged. Save the GPIO configuration. Open **OLED** (or **TFT**
when only TFT is enabled), select **TFT ILI9341 — SPI**, and set rotation to
0, 1, 2 or 3 for 0, 90, 180 or 270 degrees. Save, wait five seconds, and
restart. TFT does not need an OLED entry in I2C Sensors.
Only one display backend is active; selecting an OLED restores the I2C path.
The selection lists only compiled backends. Existing stored settings and the
`/oled` URL are preserved. If the saved display type is disabled in a new build,
select an available type, save and restart. A fresh TFT-only configuration
defaults to ILI9341; OLED-only and combined builds keep the existing OLED default.

Example wiring for an ESP32 DevKit with these GPIOs unused:

| ILI9341 signal | ESP32 GPIO |
| --- | --- |
| MOSI / SDI | 23 |
| SCK / CLK | 18 |
| CS | 5 |
| DC | 27 |
| RST | 26 |
| BL control (optional) | 25 |
| GND | GND |

Use 3.3 V logic and power the module according to its board specification.
BL is an active-high PWM control: use a suitable driver if the module exposes
the bare backlight LED rather than a logic input. MISO is unnecessary without touch.
Pins must support output, be distinct, and not be assigned to other configured
GPIO functions. Classic ESP32 flash GPIOs 6–11 are rejected. Avoid pins reserved
by your board, flash or PSRAM. Invalid assignments disable TFT at startup.

The display shows two configured channel readings at a time, with the same channel
values, units, names, visibility settings, Polish fonts and button menu.
Values use the existing formatting, with a smaller font for long readings.
Screen time advances by two positions; Screen Selection can select any position.
No sensor acquisition or conversion is duplicated. There are no charts or frame
animations. Two readings may belong to the same sensor (for
example temperature and humidity). OLED and TFT each own their rendering,
value formatting, button bindings and menu state. `display_common` shares SUPLA
channel data, configuration and button-assignment lookup. OLED overview pages
are collected by the OLED module; TFT keeps its own two-field presentation.
TFT uses dark bordered tiles and colored geometric icons selected from the
channel type. Temperature/humidity screens of a combined sensor get separate
icons; general-purpose measurements use a neutral indicator. The thermostat
icon turns orange while active and grey otherwise. Icons are cached separately
from text updates. Long labels and values are shortened with an ellipsis inside
the tile; the menu highlights the selected entry without changing its controls.
The TFT renderer uses one 1,200-byte monochrome
scratch area for a single field and a 640-byte stack scanline. It keeps no full
TFT framebuffer. Changed fields are transferred in four logical scanlines per
iteration without clearing the screen first. Identical fields are skipped.
Driver startup occurs during initialization and includes the library's reset
and power-up waits; ongoing refresh is split across iterations.

TFT Screens includes an optional **Custom Screen**, hidden by default, under
`SUPLA_TFT_ILI9341`. It is one page in the existing screen list: Screen order
uses number **12** for Custom Screen, while Clock remains **11** and previous
screen numbers are unchanged. Its Show/Hide selector and Layout (1/2/4 tiles)
use the same Save button as the other display settings and apply at runtime.
Each tile selects a channel measurement or Empty; missing sources show No data
and --. Tiles retain their positions, including empty fields. Measurements,
relay/binary states and imported energy (kWh) reuse existing icons, fonts and
partial updates. HVAC can also be selected as a Custom tile. With one tile, the page shows
a large current temperature, target temperature and ACTIVE/IDLE/OFF plus
AUTO/MANUAL status. Existing panel buttons control this explicitly selected
online thermostat: +/- adjusts the target, OK turns it on or opens the existing
off confirmation, and held OK opens the menu. Mixed 2/4-tile pages are read-only.
The ordinary dedicated HVAC screen is unchanged. A source hidden on its ordinary screen can still be used
in Custom Screen. TFT collects up to 32 measurement/state screens, plus Clock and Custom Screen.
Existing numbers 1-10, Clock 11 and Custom 12 are preserved; additional
measurement/state screens use numbers 13-34.

Display mode and the five display profiles have been removed. Old configurations
still load with their screen order, names and Show/Hide settings unchanged.
Explicit source assignments from the former profiles are retained for Custom
Screen, which stays hidden until Show is selected. Old Automatic fields become
empty; removed profile selection does not filter the ordinary screen list.
Unavailable saved sources remain selectable in the form, so saving unrelated
settings does not discard them. The two-byte TFT header and OLED blob are
unchanged. Optional Custom configuration shares `tftConfig`, with no new key
or startup rewrite; without custom names its maximum serialized size is 53 bytes including all
order entries and optional visibility settings. Each of the 32 measurement/state
screens accepts a name of up to 24 Unicode characters. Only changed names are
stored, using their actual UTF-8 length plus three bytes per entry, in the same
`tftConfig` blob. Existing names for the first eight screens are reused without
a startup migration. Worst case with all names using four-byte UTF-8 characters
is 3,224 bytes; no maximum-size text array is reserved in RAM. Allocations occur
only on loading/saving settings, never in the rendering loop. Empty/default settings are omitted; no startup
migration or rewrite is performed.

GPIO assignments use the existing `cfg` storage: five entries plus an optional
sixth for BL, with no SUPLA channel allocation or increase in blob size.
MOSI/SCK are bus assignments, not separate copies for each SPI device; CS/DC/RST/BL
are exclusive controls. LAN-reserved pins remain unavailable: sharing TFT's
Arduino SPI bus with the W5500 driver's SPI host is not supported here.
The variable-length `tftConfig` blob keeps its two-byte header. Pages use two bytes
per page plus three bytes per assigned source; empty rows have no source record.
One page with one source uses seven bytes without names; the maximum page data
remains 160 bytes (162 bytes including the header). Optional UTF-8 names add their
actual length plus three bytes per named source and a shared three-byte prefix,
up to 3,333 bytes for the entire blob. New page edits use version 3; existing
version 1/2 settings remain readable and are not rewritten at startup. No new
storage key or larger page buffer is needed. The list adds approximately 128-144
bytes of runtime RAM on ESP32; the existing 1,200-byte rendering buffer is reused.
Earlier development formats are not supported; they were never released.
GPIO assignments are read exclusively from `ChannelConfig`.
No new keys are added; the existing 264-byte
`oledConfig` remains unchanged. Backup/restore includes `/supla/cfg`,
`/supla/oledConfig` and `/supla/tftConfig`. SUPLA template IDs 60000 through
60005 preserve the six GPIO roles on export/import; these are project extensions.
No TFT RAM or configuration is introduced on ESP8266.
Firmware size and hardware behavior require a successful build and device test.

### XPT2046 touch (optional, ESP32)

Enable `SUPLA_TFT_ILI9341` in the firmware. The Builder offers **TFT ILI9341
display — SPI**, including optional XPT2046 touch. No separate touch flag is
required; **Enable touch** is disabled by default in the device settings. With
TFT excluded, the Touch settings, GPIO roles and runtime processing are excluded.
The SUPLA template extensions
60006 (SPI MISO), 60007 (Touch CS), 60008 (Touch IRQ), 60010 (Touch MOSI) and
60011 (Touch SCK) preserve these roles
on export and import.

In **GPIO Parameters**, keep the existing **SPI MOSI** and **SPI SCK** assignments,
then assign **SPI MISO**, **Touch CS** and optionally **Touch IRQ**. These are
ordinary GPIO assignments; there is no second copy of pin numbers in TFT settings.
The TFT settings include a **Touch** section with **Enable touch** and
**Swipe navigation**. Touch CS and Touch IRQ are assigned only in GPIO Parameters.
Touch is disabled by default; swipe navigation is enabled by default when touch
is enabled. After changing pins or enabling touch, save and restart using the
shared restart notice. Changing Swipe navigation applies without a restart. The
Swipe navigation setting is hidden and disabled while Enable touch is off.

Connect the XPT2046 to the same SPI bus as the display, with its own chip select,
or assign both Touch MOSI and Touch SCK for a separate bus on the original ESP32:

| XPT2046 signal | Connection |
| --- | --- |
| T_CLK | Existing TFT SPI SCK, or separate Touch SCK |
| T_DIN | Existing TFT SPI MOSI, or separate Touch MOSI |
| T_DO | GPIO assigned to SPI MISO |
| T_CS | Separate GPIO assigned to Touch CS |
| T_IRQ | Optional GPIO assigned to Touch IRQ, or unconnected |
| GND | Common ESP32/TFT ground |
| VCC | Supply according to the module specification; ESP32 logic is 3.3 V |

Separate-bus GPIO assignments use two existing `ChannelConfig` slots. They add
no persistent keys or blob bytes, since the existing `cfg` blob already stores
the GPIO slots; its maximum size and ESP8266 RAM usage remain unchanged.
No separate configuration blob or per-feature pin copy is used. On the original
ESP32 the TFT object additionally owns one `SPIClass` for HSPI; the XPT2046 reader
and drawing buffers are reused. With `SUPLA_TFT_ILI9341` disabled these roles and
the extra SPI object are excluded.

The TFT CS and Touch CS pins must be distinct. If the display's SDO/MISO is
connected too, it shares SPI MISO only when the module releases the line with
its CS high. Check this behavior on the actual module. The TFT and touch reader
use separate SPI transactions. Without IRQ, touch is polled; no interrupt is
required and no extra full-screen framebuffer is allocated. With IRQ connected,
ensure a pull-up to 3.3 V is present on the module or add an external one; the
firmware configures this GPIO as an input.

Swipe left selects the next page and swipe right selects the previous page.
Navigation reuses the existing page list, Screen order, Show/Hide rules and
wrapping. A single gesture changes at most one page. On a single thermostat
screen, tap the **52 × 44 pixel −/+ buttons** to change the setpoint by **0.1°C**.
They appear below the temperature arc in portrait orientation and below the
current temperature on the right in landscape. When the thermostat toolbar is
shown, its two buttons turn the thermostat on or open the off confirmation
(power), and switch between **Auto** and **Manual**. The gear icon in the top
bar opens the menu.

In layouts with two or four tiles, or **List — 8 rows**, tap a thermostat tile
to open controls for that thermostat. Use **− / OK / +** to change its setpoint
or turn it on/off, and **…** to open its menu. Turning off shows two large touch
buttons: tap **Yes** to confirm and turn the thermostat off, or **No** to cancel.
Physical **− / + / OK** buttons retain their selection and confirmation behavior.
Temperature adjustment is unavailable while the thermostat is off.

Tap the top clock bar to open the menu even when the current page has no
thermostat. A gear icon on the left of the top bar marks the menu when touch
control is enabled. In menus, the bottom **− / OK / + / back** controls change the
selection, confirm it or return. Swipe navigation is suspended while a menu or
thermostat control panel is open. Touch control does not require physical panel
buttons. With `SUPLA_RELAY`, tap a relay tile to toggle it. This works
in tile and list layouts, including when **Swipe navigation** is disabled.
Only online relays managed by this device can be controlled. Shutter tiles remain read-only.
If the display is asleep, the first touch only wakes it; lift the finger before
performing another gesture.

The **Network / Sieć** menu shows the active Wi-Fi/LAN interface, its current
IPv4 address and the SUPLA connection status. Values refresh while this screen
is open; **OK** or **back** returns to the menu. This is part of
`SUPLA_TFT_ILI9341` and requires no additional configuration.

For future integration, `TftIli9341::lastTouchEvent()` exposes the latest event
without allocating memory. Its `sequence` changes for each update; `events`
contains the `TftTouch::Event` bits, and `x`/`y` are screen coordinates. `page`
is the configured page ID in the page editor, or the legacy frame index; `tile`
is zero-based and `screen` identifies the source. A value of 255 indicates no
matching tile/source, for example an empty cell, gap or top bar. The target is
captured on Press and retained for Tap/Release, including Release after a swipe
has already changed the displayed page.

The **Touch diagnostics** fields in the existing **Touch** settings section show
the latest raw X/Y and pressure, mapped screen position, event, action, axis
mapping and button areas. Touch the TFT, then select **Refresh readings** to
update this snapshot. The button refreshes only the diagnostic fields and
preserves unsaved form values; it does not save settings or require a restart.
In device configuration mode, touch samples remain available for diagnostics
and do not trigger display control actions.

Raw X/Y samples are filtered before conversion to screen coordinates. The
default raw ranges, axis swap and inversion are constants in `tft_touch.h`,
with mapping for all four rotations and clamping to the screen area. These
defaults require verification on the module and may need adjustment; there is
no calibration wizard, GUI setting or stored calibration data.

Enable touch and Swipe navigation reuse spare bits of the existing two-byte
`tftConfig` header: no new key and no increase in its serialized size, including
the existing 3,333-byte worst case. Only assigned touch GPIO roles use the
existing `cfg` slots; each assigned role uses a five-byte slot, up to
15 bytes already reserved in the fixed-size blob. Its serialized size does not
grow, and unused IRQ creates no assignment. Backup/restore continues to
use `/supla/tftConfig` and `/supla/cfg`. No touch RAM or configuration is added
on ESP8266. SPI wiring, calibration accuracy and touch behavior require a device
test; host tests do not replace those checks. The added runtime state
is estimated at approximately 72 bytes per TFT instance on ESP32, plus temporary
sample arrays of 30 bytes on the stack; firmware Flash growth is not measured.

### ESP32-2432S028 / CYD2USB: GPIO examples

The supplied board photo shows an ESP32-2432S028 with both micro-USB and
USB-C connectors. This matches the CYD2USB layout. The LCD controller cannot
be identified conclusively from the rear photo: dual-USB boards are documented
with ST7789, so do not assume that this is the ILI9341 version.
See the [CYD2USB example project](https://github.com/r4jrk/cyd2usb-tft-etouch-sample)
and [board variants](https://github.com/kthxbyte/platformio-esp32-2432s028).

The following are GPIO reference examples, not a working ST7789 display preset.
The current firmware only provides the ILI9341 renderer and requires a TFT RST
GPIO. The CYD mapping uses board reset instead of a separate LCD reset GPIO
(`TFT_RST = -1`). Supporting that wiring requires allowing an unassigned TFT
RST; an ST7789 panel also requires its own supported driver initialization.
Selecting ILI9341 or assigning a spare pin as RST does not resolve these gaps.

The standard CYD display wiring is:

| GPIO Parameters function | ESP32 GPIO | Note |
| --- | --- | --- |
| SPI MOSI | 13 | LCD data |
| SPI SCK | 14 | LCD clock |
| TFT CS | 15 | LCD chip select |
| TFT DC | 2 | LCD data/command |
| TFT BL | 21 | Backlight, active high |
| TFT RST | Unassigned | Reset connected to board reset; currently unsupported |

These are existing PCB connections; no external LCD wiring is needed.
LCD MISO is GPIO12 and is unused by this renderer. Touch uses separate signals
and is not supported by this feature. GPIO21 is already the backlight control;
do not use it as I2C SDA. For a sensor on CN1, GPIO27 can be SDA and GPIO22 SCL.
Check the [CYD pin reference](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/PINS.md)
and [LCD reset configuration](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/DisplayConfig/User_Setup.h)
against the actual board revision.

Example 1: display GPIO assignments only, using the existing template format:

```json
{"NAME":"CYD2USB GPIO","GPIO":[0,0,60003,0,0,0,0,0,0,60000,60001,60002,0,0,0,0,0,60005,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]}
```

Example 2: the same assignments plus I2C SCL on GPIO22 and SDA on GPIO27:

```json
{"NAME":"CYD2USB GPIO + I2C","GPIO":[0,0,60003,0,0,0,0,0,0,60000,60001,60002,0,0,0,0,0,60005,608,0,0,0,0,640,0,0,0,0,0,0,0,0,0,0,0,0]}
```

Both arrays contain 36 template slots for the classic ESP32. Slot indices are
not GPIO numbers; the examples follow `TemplateParameter::getGPIO()`.
Functions 60000/60001/60002/60003/60005 mean MOSI/SCK/CS/DC/BL respectively;
608/640 mean I2C SCL/SDA. TFT functions require `SUPLA_TFT_ILI9341`, and the
second example also requires `SUPLA_I2C`. Template import replaces GPIO
assignments and does not select the LCD driver, rotation or sensor type.
The examples omit touch, SD, audio and RGB LED assignments.

## OLED HVAC schedule selection

With `SUPLA_OLED`, `SUPLA_HVAC` and `SUPLA_BUTTON`, the OLED panel menu
includes "Program / Manual" when a thermostat is available.
Hold the panel OK button to open the menu, select the item with minus/plus,
and press OK. The selection starts with the current schedule mode of the
thermostat controlled by the panel. Minus/plus selects Program (weekly
schedule) or Manual; OK applies the selection. A rejected change
shows "Save failed" and keeps the selection open.
This item is separate from HEAT/COOL/AUTO/OFF; AUTO means HEAT_COOL.
The feature reuses existing HVAC runtime settings and adds no persistent
configuration keys or blobs. The panel menu labels and prompts are in English.

## HVAC absolute temperature limits

With `SUPLA_HVAC`, `/hvac` includes an
"Absolute temperature limits" section for ROOM min/max and AUX min/max.
These bounds are separate from auxiliary temperature setpoints. Each minimum
must be lower than its maximum; invalid values or conflicting configured
temperatures reject the save. When the bounds change, program temperatures in
both applicable weekly schedules are clamped to the nearest accepted bound.
Program modes and time assignments stay unchanged. Programs that still fail validation (for example,
an invalid heating/cooling separation) reject the save before schedules change.
Existing rules adjust the current operating setpoints to the accepted range.
The bounds use the existing HVAC configuration blob, survive a restart, and
remain protected against changes from the server. No extra flag or storage
keys or supla-device library changes are required. The project-owned HTML
component restores the bounds before HVAC initialization and applies changes
through the library's public setters. When changing the thermostat function,
save it first and then set the bounds for that function.

## Energy meter state

HLW8012, CSE7766, CSE7761, BL0939, BL0942, ADE7953 and INA219 count energy
regardless of relay state. Each meter channel requests a flash save once it
has accumulated at least 10 Wh and at least 30 minutes have passed since the
last successful shared state save. Bidirectional channels count imported and
exported energy together for this threshold. A relay change, counter reset or
calibration can save the current reading earlier and restart both intervals.
PZEM meters read their energy totals from the module itself.

## BL0939 bring-up

Enable `-D SUPLA_BL0939` and configure exactly one BL0939 RX/TX pair in
GPIO Functions. On Sonoff Dual R3 v2, select RX GPIO26 and TX GPIO25.
RX reserves two consecutive electricity-meter channels (A/B); TX has no channel.
Both inputs are supported, using UART 4800 baud, 8N2 and chip address 5
(the address used by the reference protocol's `0x55`/`0xA5` commands).
ESP8266 uses the existing software UART helper; ESP32 uses UART1 exclusively.
Choose free pins; using GPIO1/3 on ESP8266 disables Improv, and active serial
logging reserves GPIO1. No BL0939 code or GPIO entries run when the flag is disabled.

Default scaling targets Sonoff Dual R3 v2 (1 mOhm shunt, 1950/0.51 kOhm
divider, 1.218 V reference), as documented by the ESPHome BL0939 driver.
For other boards, verify the analogue circuit and supply positive compile-time
`SUPLA_BL0939_VOLTAGE_REFERENCE`, `SUPLA_BL0939_CURRENT_REFERENCE` and
`SUPLA_BL0939_POWER_REFERENCE` values (raw-register units per V, A and W).
Non-positive values disable measurements. No HLW8012/BL0937 coefficients
are assumed. Each input publishes current and active power with shared voltage.
The Sonoff Dual R3 v2 template supports import and export using RX 8128 and
TX 3200. Enable `SUPLA_BL0939` to expose both meters and template mappings.
Imported energy is estimated separately for A/B by integrating positive active
power; the hardware impulse counters are not used. The first sample after
startup, invalid checksum, timeout or a sample gap exceeding 1500 ms establishes
a new time baseline without adding energy for the gap. Negative power does not
increase imported energy. No exported energy is reported.
Each meter saves its counter and fractional remainder through SUPLA state
storage under the [energy meter save policy](#energy-meter-state), and supports counter reset. A sudden power loss can
lose energy accumulated since the last save. Two meters add 32 bytes of state
payload and no configuration keys or additional files. Existing firmware with
only input A gains a second consecutive channel, so check channel assignments
before enabling this version. Calibration GUI, temperature, alarms and SPI
are not implemented.

## ADE7953 / Shelly 2PM Gen3

Enable `-D SUPLA_ADE7953` and select the `Shelly 2PM Gen3` template, or assign
primary I2C SDA GPIO6, I2C SCL GPIO7, ADE7953 RST GPIO0 and ADE7953 IRQ model 3
GPIO1. The Gen3 board uses I2C address `0x38`, not SPI. IRQ is kept as an input
and identifies the Tasmota model; measurements are polled without interrupts.
The reset sequence is non-blocking: GPIO0 is held low for at least 1 ms, released,
and the driver waits 100 ms before probing and initializing the chip.

Two consecutive SUPLA electricity-meter channels are reserved. ADE input A is
reported as Relay 1 (GPIO5) and input B as Relay 2 (GPIO3); unlike Shelly 2.5,
the Gen3 mapping is not swapped. Both channels report the common mains voltage
and separate current, active power and imported active energy. Energy is
integrated from positive active power in firmware, so volatile ADE accumulation
register overflow cannot corrupt the total. Communication gaps and failed or
partial I2C reads are excluded. After three read failures both channels go
offline and the driver performs a delayed reset/retry without blocking.

All Shelly 2PM templates (IRQ model 3) use the same starting calibration
based on [measurements from one Gen4 unit](https://github.com/automatous-io/shelly-gen4-esphome/blob/main/configs/shelly-2pm-gen4.yaml#L20-L36).
The default multipliers are 0.9811 for voltage, 3.747 and 3.808 for current
on A and B, and 3.679 and 3.718 for active power on A and B. Verify both
channels against a reference meter. The correction affects future energy
increments only. References can be overridden at build time with
`SUPLA_ADE7953_VOLTAGE_REFERENCE`, `SUPLA_ADE7953_CURRENT_REFERENCE_A/B`
and `SUPLA_ADE7953_POWER_REFERENCE_A/B` (separate macros for A and B).
There is no calibration form or persistent calibration configuration;
previously saved `adeCal` values are ignored.

Each channel persists a `uint64_t` energy counter and fractional remainder
(32 bytes total state for A/B) through the existing SUPLA state storage every
10 minutes. Counters survive normal restart, support the standard reset command
and saturate instead of wrapping at `UINT64_MAX`. A sudden power loss can lose
only energy accumulated since the last state save. Template import/export is
symmetrical for IRQ IDs 3456..3461 and reset ID 9472; Gen3 uses IRQ ID 3458.

References:
https://github.com/arendst/Tasmota/blob/development/tasmota/tasmota_xnrg_energy/xnrg_07_ade7953.ino
https://www.analog.com/media/en/technical-documentation/data-sheets/ADE7953.pdf

## BTNADC template import and export

Enable `-D SUPLA_BTNADC` together with `SUPLA_BUTTON` to import and export
`"BTNADC":[750,500,250]` in board templates. Values retain their order and must
be integers from 0 to 4095. ESP8266 supports up to three buttons; ESP32 supports
up to fourteen. The array describes exactly one resistor ladder input.

A legacy ESP8266 template with thirteen GPIO entries and BTNADC creates the
ladder on A0. Other templates, including ESP32 templates, must explicitly assign
the resistor ladder function (`4704`) to one GPIO. Export includes that GPIO and
the configured ADC values. Multiple ladder inputs cannot be represented by this
flat array and produce the existing unsupported-template warning on export.

Imported buttons use tolerance 30, the legacy button function and the ladder's
control group. Adjust each button's group and other settings in Button Parameters.
BTNADC exports target values only; tolerances, functions and individual groups
are not part of this format. Without SUPLA_BTNADC, BTNADC is neither read nor
exported, and the existing ladder configuration remains available.

Storage reuses the existing versioned `ladderConfig` blob and its backup path;
no new keys are added. One ESP8266 ladder costs 11 bytes for one button or
25 bytes for the maximum three buttons, excluding storage overhead. A separate
blob or per-field keys would add storage overhead without providing extra data.

## INA219 DC energy meter (ESP8266 and ESP32)

Enable `-D SUPLA_INA219`. PlatformIO uses `Adafruit INA219` 1.2.3;
SuplaDevice `OnePhaseElectricityMeter` handles reporting, units and remote
counter reset. Assign **I2C SDA** and **I2C SCL**
in **GPIO Functions**, enable **INA219** in **I2C Sensors**, save, select
the desired locations, save and restart.
One module at address `0x40` creates one electricity meter channel: voltage (V),
current (A), active power (W) and forward/reverse active energy (kWh).
The single-phase channel represents DC; AC frequency, power factor and reactive
power are not reported.
Without the flag, no INA219 UI, runtime object or sampling is included.

Connect VCC to 3.3 V, GND to ESP ground and SDA/SCL to the configured pins.
Connect source positive to VIN+ and load positive to VIN-, with a common ground
for the source, load and ESP. The driver uses the library's `32V_2A` calibration
for a 0.1 ohm (R100) shunt; this calibration name is not a 32 V input rating.
Voltage is measured at VIN- relative to GND. Current is reported as an absolute
value; signed power is calculated as voltage times signed current. Positive
power increments forward energy and negative power increments reverse energy.
SuplaDevice schedules one-second readings using millis(). Energy is integrated
only between valid readings no more than three seconds apart. I2C failures mark
the channel offline and pause integration; reconnection is retried without
blocking waits. The counters use the [energy meter save policy](#energy-meter-state),
so a sudden power loss can lose unsaved increments. Remote reset clears both
counters and schedules a state save.

Each INA219 uses a four-byte I2C record and stores its forward and reverse
energy counters in 16 bytes of EEPROM state. With two buses the two meters
use 32 bytes of state. EEPROM state is separate from the configuration backup.

## Zigbee subdevice

`SUPLA_ZIGBEE` also groups all Zigbee channels under **Zigbee** (subdevice ID 255).
Local channels, DS18B20
subdevices and channel numbers retain their existing behavior. No additional
configuration is stored and no channel scanning is performed.
If an existing DS18B20 configuration uses ID 255, Zigbee grouping is disabled
for that boot and Zigbee channels remain on the main device (ID 0).
When grouped Zigbee channels exist, the name Zigbee is sent approximately
6 seconds after each SUPLA registration. No separate grouping flag is required.

## RMII Ethernet hardware (ESP32)

Select `SUPLA_LAN_RMII` for classic ESP32 or `SUPLA_LAN_W5500` for SPI Ethernet.
Old builder board flags map to RMII; select their wiring again in the GUI or template.
The Ethernet page uses one Save action for hardware and network settings.

For RMII, choose LAN8720, WT32-ETH01 or LAN8710A, or edit PHY address (0-31),
POWER/ENABLE (-1: no GPIO control), MDC, MDIO and the 50 MHz clock.
Defaults: PHY0, no POWER, MDC23, MDIO18, external clock on GPIO0.
WT32-ETH01 uses PHY1/POWER16; the LAN8710A example uses PHY0/POWER5.
For ESP32-PoE with PHY_PWR on GPIO12, set POWER=12 and use the address and clock
specified by the board. LAN8710A needs hardware verification. POWER uses Arduino
ETH power control; separate reset and polarity are not configurable.
Save and restart to apply. Wi-Fi remains available; active and saved LAN GPIOs
stay reserved until restart.

Templates import/export `"LAN":[1,address,power,mdc,mdio,clock]` alongside `GPIO`.
Clock: 0=GPIO0 input, 1=GPIO0 output, 2=GPIO16 output, 3=GPIO17 output.
Example: `"LAN":[1,0,12,23,18,0]` (PHY0/POWER12/external GPIO0 clock).
See `template_boards.json`. Missing LAN preserves settings; invalid parameters
or channel assignments to LAN pins are rejected.

Storage: one optional `lan_rmii` key in `/supla-dev.cfg`, six-byte versioned blob,
24 serialized bytes maximum for the one supported interface. Defaults create no
key. Five separate one-byte keys would take 95 bytes (blob saves about 75%).
RAM: two six-byte active/saved records, a six-byte GUI record and two status bytes;
configured storage adds one KeyValue node and six payload bytes. ESP8266 excludes
this feature entirely. Backup already exports and restores `/supla-dev.cfg`.

## Zigbee temperature and humidity sensor (ESP32-C6)

The **ZIGBEE** page lists devices announced on the Zigbee network since the
gateway started. Each entry shows its IEEE address, current NWK address and
Join/Rejoin/Leave state. Pairing does not require a free SUPLA channel; an
unknown device may join and remain visible without a supported measurement.
The page separates network/interview status, the last received device data and
saved SUPLA channels. Each channel entry shows the latest values received since
the gateway started.
The gateway saves device IEEE addresses and available Manufacturer/Model data.
After a restart, saved devices appear as "Saved before restart" until they announce
again; NWK addresses and measurement values are refreshed from live reports.
"Forget from list" removes an entry without a SUPLA channel from this saved
list; it does not remove the device from the Zigbee network.
After an announcement, the gateway interviews one device at a time: it reads
active endpoints, their simple descriptors and Basic attributes when available.
The page shows interview status, endpoint IDs, profile/device IDs and bounded
cluster lists. **Retry interview** repeats discovery without pairing or changing
SUPLA channels. Sleeping battery devices may show Partial or Failed until they
wake and answer; details are retained in RAM for the most recently interviewed
device. Saved Manufacturer/Model data remains available after a restart.

The gateway also lists standard ZCL temperature (0x0402) and humidity (0x0405)
capabilities. A cluster in the endpoint descriptor is only a candidate; a
valid measured-value report confirms it. Values are normalized from ZCL units
before they reach SuplaDevice. Joining or confirming a capability does not
create a SUPLA channel. For an endpoint with confirmed values, choose
temperature, humidity, or both on the Zigbee page to add the corresponding
SUPLA channel. Battery percentage from Power Configuration (0x0001) is
attached to an existing sensor channel when the device reports it.

For an unknown Tuya sensor, the profile wizard also offers an optional battery
DP. Select a DP that reports a raw percentage from 0 to 100; the preview shows
the received value before saving. The battery uses the sensor's existing SUPLA
channel. The wizard can create an independent general purpose measurement
(KPOP) channel from a numeric Tuya DP or a numeric ZCL attribute already
received by the gateway. A motion profile can additionally create an optional
illuminance channel with the `lx` unit. Choose the divisor and check the
converted preview. Use dedicated SUPLA channels for temperature and humidity;
pressure requires a dedicated Zigbee profile and is unavailable in this wizard.

`SUPLA_ZIGBEE` enables the first Zigbee bridge variant in the
`GUI-Generic-NX_ESP32C6_ZIGBEE_4MB` environment. It creates SUPLA temperature/humidity
channels for saved sensors. Tuya TS0041 buttons with a matching On/Off output cluster
are added as SUPLA ActionTrigger channels after interview and restart.
Single, double and hold presses map to the corresponding SUPLA actions;
enable the desired actions in SUPLA to receive them.
Under **Last discovered device > Received values (raw Tuya DPs)**,
expand **Last Tuya frame (EF00)** below the received values to inspect
the last EF00 frame for that device's IEEE, regardless of source endpoint. This section is available
even for unrecognized devices with no decoded DPs and shows a message if no
EF00 frame has been captured; this is not proof that the device has not transmitted.
The display includes actual source and destination endpoints, the ZCL command,
frame and payload lengths, payload HEX, decoded DP count and decoder result.
Endpoint rejection, unsupported commands (including 0x05 and 0x06) and malformed
reports are distinguished. Data processing filters and supported DP commands are unchanged.
Capture is limited to 256 bytes; longer frames are explicitly marked as truncated.
For diagnosis: wake the sensor, refresh **Received values**, then copy the
endpoints, command, payload HEX and diagnostic result from **Last Tuya frame (EF00)**.
Decoded DP values above the frame are the latest values collected across reports.
Diagnostics use RAM only, are cleared when discovery switches to another device
or after reboot, and require no additional compile-time flag beyond `SUPLA_ZIGBEE`.

When configuring a binary sensor, select the IAS Zone source, then enable **Add tamper channel**
under **Additional channel (optional)**. KPOP can be selected independently. For a recognized IAS binary profile, choose
**Configure manually** to enable the tamper channel. After restart, the additional binary
channel reports bit 2 of IAS Zone Status from the same endpoint. Devices that report tamper separately through ZCL attribute FC11/2000 use that reading once received.

With `SUPLA_ZIGBEE_GENERIC`, unknown devices also show **Observed command patterns**.
Up to four candidate fingerprints are retained for the active learning session,
with endpoint, cluster, command, payload and a saturating occurrence count. On/Off and Level
Control command names are hints, not proof of Single/Double/Hold semantics.
In **Configure > Button > Learn buttons**, perform the requested action and
review its signature before **Save**. Buttons may differ by endpoint, command
or payload. Only traffic received from the selected device after learning starts
is collected. Select and confirm the desired command; a following Stop/release
is not automatically classified as Hold or assigned to another button.
Actual button-like traffic also promotes an endpoint to a **Button / ActionTrigger
candidate**, independently of gesture learning. **Add ActionTrigger** starts
an endpoint-specific configuration in RAM. **Learn actions** lets you choose
Single, Double or Hold; **Confirm** stages the assignment and **Save** creates
the channel or updates its saved actions. Saving without learned actions creates
an empty ActionTrigger channel. Leaving without Save does not reserve a channel.
The UI distinguishes **Confirmed (Staged)**, **Unsaved changes** and **Saved**;
fingerprints and command details are available under **Advanced**. Observed
endpoints remain eligible even outside the interview's three-descriptor limit.
The current-device evidence buffer retains the latest pattern for up to four
endpoints in RAM; it does not automatically interpret a command as a gesture.
Tuya BOOL/ENUM events use decoded DP/type/value fingerprints, independent of
transaction counters; their meaning stays unknown until learned. Numeric Tuya
sensor values remain on the existing sensor path. Multistate Input PresentValue
is similarly observed without guessing its meaning. A release may be displayed
as a protocol hint, but the existing saved ActionTrigger format supports only
Single, Double and Hold; there is no separate saved Release action or automatic
manufacturer/model-wide reuse of learned button signatures in this increment.
`SUPLA_ZIGBEE` also enables unknown-device cluster detection by default.
The internal `SUPLA_ZIGBEE_GENERIC` flag is set automatically in code and does
not need a separate entry in `platformio.ini`.
Known model and saved profile mappings retain priority. Declared clusters are
candidates; standard temperature/humidity channels require valid standard data.
For unknown devices, Configure suggests Tuya sources only when declared
capabilities and unambiguous numeric candidates agree. Temperature suggestions
use /10 for raw 101..850 or -400..-1, humidity uses /1 for raw 1..99, and battery
100% is suggested only with distinct temperature and humidity candidates.
Zero, enum and ambiguous values are not inferred. Suggestions remain unverified
until checked against actual device readings; Save confirms the mapping through
the existing profile mechanism. Diagnostics distinguish STANDARD_ZCL, TUYA_DP,
SAVED_PROFILE, KNOWN_MODEL and UNKNOWN; mapped sources still await valid values.
For unknown Tuya devices without declared capabilities, a separate
`TUYA_DP_VALUE_PATTERN` section offers lower-confidence suggestions. One unique
VALUE in raw 150..350 (/10) or 1500..3500 (/100) suggests temperature; accompanying
VALUEs in 1..100 are shown as ambiguous humidity-or-battery candidates. DP numbers
do not determine the suggested role. In Configure, suggestions do not preselect
sources. Click **Use as temperature**, **Use as humidity** or **Use as battery**
to choose a proposed role and scale, or use the existing dropdowns. Humidity and
battery interpretations remain ambiguous. All fields remain editable; only
**Save** stores the mapping. Leaving
without Save makes no configuration change. A lone percentage, zero, ENUM or BOOLEAN
does not produce a measurement suggestion. No history or automatic channel is added.
Battery percentage is used
only when a valid standard battery attribute arrives. Other declared capabilities
(switch, dimmer, pressure, occupancy, IAS Zone, metering and electrical measurement)
are shown as candidates in device details and discovery logs, without automatic
channel creation or guessed attributes, units, scaling or Tuya DP mappings.
Wake sleepy sensors and retry incomplete interviews. Descriptor details are
limited to three endpoints and eight clusters per direction; capability detection
uses the full input cluster list for each interviewed endpoint.
For a saved Zigbee button or motion sensor, expand **Local control** under its
SUPLA channel. Assign a GPIO relay, expander relay or RGBW channel and choose
Turn on, Turn off or Toggle for each press or motion transition. Motion still
updates its SUPLA binary sensor. Local actions use SuplaDevice's LocalAction mechanism and run
independently of Wi-Fi, Internet and the SUPLA Cloud while the coordinator is
running in normal mode. Saving the mapping
restarts the gateway; the mapping stays in `/supla/zigbee` and is included in
configuration backups.
The coordinator starts in normal mode, even without a Wi-Fi connection. With
saved local actions it also remains active in configuration mode, so those
actions can continue without configured Wi-Fi.
SUPLA registration is not required for Zigbee;
without local actions the Zigbee radio stays off while the configuration AP is
active. Open the
**ZIGBEE** page in the local web interface and select **Pair new device**.
The **Advanced / Raw Zigbee data** section shows the last received Zigbee
command. Press a remote button and refresh the page to compare its cluster,
command and payload; only the latest command is held in RAM.
The network accepts pairing for 180 seconds. Put a TH03Z
(`TS0201`, `_TZ3000_dowj6gyi` or `_TZ3000_qsefbina`) into pairing mode during
that interval. The device appears in the Zigbee network list after its
announcement. Pairing alone does not assign a SUPLA channel. The gateway restarts
if a channel is later added through configuration. The Zigbee stack stores the network and
bindings across restarts. Device mappings and custom profiles are stored in
`/supla/zigbee`.
The ZIGBEE page also shows the IEEE address, endpoint, Manufacturer and Model
of the last detected device, including devices that do not yet have a SUPLA
channel. Open pairing, reset the sensor and refresh the page. This diagnostic
raw measurements are kept in RAM until the gateway restarts. For an unknown Tuya
device, the page shows its latest DP values. Select **Configure**, choose
Temperature, Temperature + humidity, or Humidity, then select the DP source and
format for each measurement. The preview shows the converted physical value.
Calibration remains in SUPLA. Profiles are matched by Manufacturer and Model
for subsequent devices. A saved GUI profile takes precedence over a built-in
Tuya definition for the same device. Temperature-only devices use `BASE_TEMP`; temperature
and humidity devices use `BASE_TEMP_HUMID`.
For `_TZE200_3towulqd / TS0601`, automatic profile matching is disabled
while manual setup is being tested. The manual wizard works with any unknown
device reporting suitable values. It lists received DP values by datatype.
For a known manufacturer and model it suggests the definition's DP mapping;
otherwise it preselects a source only if there is one compatible candidate.
When several numeric DPs exist, the wizard may tentatively suggest the only
value above the 0–100 battery percentage range for illuminance. This does not
identify the DP; change the lighting and confirm which raw value changes.
Verify the live previews before saving. A manual motion and illuminance profile
adds two SUPLA channels. For `_TZE200_3towulqd`, DP 1 is motion
(0 = detected, 1 = clear), DP 12 is illuminance in lx, and DP 4 supplies the
battery percentage. Motion uses a
free channel in `BASE_BINARY_SENSOR` and illuminance uses a free channel in
`BASE_KPOP`; both are allocated automatically. The sensor may report inflated
illuminance values, so compare them with a reference before relying on lux
thresholds.

This variant stores up to 16 Zigbee devices, subject to the available SUPLA
channel ranges. Temperature uses channels 50–54; humidity and combined
temperature/humidity share channels 55–59. The ZIGBEE page lists IEEE addresses, endpoints
and SUPLA channel numbers. Motion uses channels 110–123 and illuminance uses
channels 80–89.
**Remove** deletes a sensor's mapping and restarts
the gateway even if the coordinator is temporarily unavailable. When active,
the coordinator also asks a reachable sensor to leave the Zigbee network. Its SUPLA channel can be
reused by the next sensor after restart. If the
sensor is offline, reset it before pairing it again. The firmware does not yet verify
Zigbee models for standard temperature/humidity reports. A small built-in
definition reads Tuya temperature (DP 1 / 10) and humidity (DP 2) from
`TS0601 / _TZE200_vvmbj46n` when its interview confirms input cluster
`0xEF00`. Other Tuya models can use profiles created in the GUI; the firmware
does not assume that every `TS0601` has the same DP mapping. Pair only intended
sensors during the open interval. The C6
partition table keeps the previous file-system location and uses
the former coredump area for Zigbee network storage. Because the firmware
uses nearly all of a 1,966,080-byte OTA slot, this environment enables
`SUPLA_HTTP_UPDATE` with two OTA slots in 4 MB. Check the firmware size after
building: each OTA image must fit in one slot.
The **TOOLS** page accepts a firmware file for OTA updates. The first update
to this partition layout must be uploaded over USB/UART. Flashing
a device with existing coredump data may require erasing that area before
first pairing.

When backup support is enabled, the archive includes `/supla/zigbee` but does
not include the Zigbee network partition;
restoring onto a different ESP32-C6 requires pairing the sensor again.
The experimental Zigbee configuration format is version 10. It does not read
previous Zigbee configuration formats.

`SUPLA_GPIO_PARAMETERS` is enabled automatically when `SUPLA_RELAY` or
`SUPLA_LIMIT_SWITCH` is enabled. It provides the **GPIO Electrical Parameters**
page for relay, LED and binary-sensor active-state and pull-up settings.

## GPIO expander capacity

ESP8266 and ESP32 builds with expander support allow up to **5 expanders** and
**68 configured expander pins in total** by default. The limits are defined
centrally in `src/src/io_expander/io_expander.h`; no numeric limit flags or
`SUPLA_EXTENDED_IO` are required in `platformio.ini`.

An expander support flag such as `SUPLA_MCP23017` is still required. These
capacities do not add drivers, another I2C bus, or additional
SUPLA channel numbers. Existing channel allocation limits still apply.

Pin records and relay/button bindings use checked, configuration-sized heap
allocations instead of arrays reserved for the maximum pin count. Five small
device slots remain fixed. Empty configurations allocate no pin or binding
arrays. Loading and saving use a temporary buffer sized to the actual blob
(3-426 bytes), released afterwards; no maximum-size buffer is kept on the
stack or in static RAM. Pin capacity grows only during configuration edits,
not during regular operation. Saving expander changes schedules a restart;
after loading, pin capacity matches the saved count. Binding arrays are sized
once during setup. Insufficient memory rejects the configuration edit/load
or prevents expander setup, as applicable.

The expander blob remains version 1 with the same key and backup path. Only
configured records are stored; older BASE and extended-capacity backups retain
the same binary format. Full boneIO support remains a separate feature.

## Expander JSON in Template Import

Expander support automatically adds **Current Expander JSON** in **Tools** when
an expander is configured. Copy it into the existing **Template Import** field
to change the expander configuration. No separate profile or JSON feature flag
is used. Configure I2C SDA/SCL on the GPIO page first.

The format is `{"EXPANDERS":[...]}`. Each expander requires `slot` (0-4),
`type` (`PCF8574`, `PCF8575`, `MCP23017`, `PCA9535` or `PCA9685`, enabled in this firmware),
`address` (for example `"0x20"`) and `pins`. The import replaces the entire
expander list; `{"EXPANDERS":[]}` clears it. The same object may include
`NAME` and `GPIO`. All included sections are parsed and validated before saving.
Without GPIO, the existing GPIO configuration is retained. Without NAME, the
existing name is retained. Current Template exports GPIO and EXPANDERS together.

Example, using illustrative pin assignments rather than a boneIO hardware map:

```json
{"EXPANDERS":[{"slot":0,"type":"MCP23017","address":"0x20","pins":[
  {"pin":0,"function":"relay","group":1,"active_level":"LOW","startup":"off"},
  {"pin":1,"function":"button","group":1,"active_level":"HIGH","button_type":0,"button_function":0},
  {"pin":2,"function":"binary","active_level":"HIGH"}
]}]}
```

Pins require `pin`, `function`, and either `active_level` (`LOW` or `HIGH`) or
the existing raw `flags` byte. The old JSON field `inverted` is not accepted.
For outputs, LOW means active low and HIGH means active high. Outputs
also require `startup` (`off`, `on`, `restore`) or `flags`; no board-specific
polarity or startup state is guessed. `group` defaults to 0 and links buttons
to outputs as in the existing UI. Roller and PWM outputs require a nonzero
group. Roller shutters require an UP/DOWN pair. PCA9685 PWM groups use the
output combinations described in the I/O Expanders section. Functions are
`relay`, `button`, `binary`, `roller_up`, `roller_down`, `rgb_r`, `rgb_g`,
`rgb_b`, `cct_warm`, `cct_cold`, and `hvac`, subject to existing firmware
capabilities.
For relay pins with a nonzero group, the channel number is assigned as
`group - 1`; a conflicting explicit `channel` is rejected. This keeps relay
channel order aligned with device groups regardless of expander pin order.
Button type uses the existing values 0-3; button function uses the existing
three-bit field 0-7 (0: relay control, 4: roller UP, 5: roller DOWN).
For expander buttons, `config_button: true` enables configuration-mode access.
The I/O page provides the same **Config mode: Enabled/Disabled** choice as
native buttons. The gesture (10 clicks or hold) and hold/multiclick timing
follow the global settings in **Additional**, including `cfg_hold`.
Output-group control remains available. A single click leaves configuration
mode and restarts the device; these gestures never request a factory reset.
Central-control buttons do not
receive configuration gestures.
The setting reuses the existing expander configuration under `SUPLA_IO_EXPANDER`;
no additional build flag or configuration key is needed. Export preserves this
setting in bit `0x40` of `flags` for button pins.

Export uses `flags` to preserve every bit of the existing configuration.
Friendly fields, if provided alongside `flags`, override their corresponding
bits independently of JSON field order.

`channel` is optional for new pins. Import first uses the existing allocator
and preferred ranges, then additional free SUPLA numbers when necessary;
HVAC remains restricted to its existing range. GPIO, sensors, runtime channels
and Zigbee reservations are checked. Existing pins retain their channel numbers;
changing an existing grouped output's group is rejected. Existing unchanged
pins retain their original order even when export groups them by expander.
Adding, removing or changing channel types can still invalidate the library's
saved state stream, just as ordinary hardware configuration changes do.

Input is limited to 8192 data bytes excluding whitespace outside strings,
32768 total formatted bytes, 5 expanders and 68 pins. Addresses must be
unique within each bus, and pins within each expander. Symbolic names such
as `P10`, new sensor definitions and device-profile
objects are not accepted. Keys and enum strings use the unescaped spelling
shown above. All records are validated before saving; invalid JSON does not
replace the stored expander configuration.

Expander JSON does not require a schema version. NAME/GPIO/EXPANDERS is supported
without additional sections. GPIO must have the platform's complete slot count
and use supported existing template mappings. The combined path rejects PWM
template IDs, resistor ladders, BTNADC and LAN settings before writing;
configure these through their existing separate paths. Existing I2C sensor
configuration is preserved; changing its configured SDA/SCL is rejected.
Recognized existing GPIO channels retain their numbers and settings.

JSON import uses the existing `ioExpanders` blob
through ConfigInstance, just like manual expander configuration. It does not
create a temporary file or provide an atomic replacement guarantee.
Changes take effect after restart. Template imports and backup restore are
blocked during the pending restart. Other configuration pages remain available.
Existing backup paths remain unchanged. Combined import writes the existing
expander blob, then the GPIO blob and optional name. A storage failure or power
loss may leave a partially written configuration; rollback is not guaranteed.
Invalid or unsupported input is rejected before any write. Full boneIO support
and a transaction for the complete TAR restore remain separate stages.

## Output state after restart

### XL9535 / PCA9535 relay modules

Enable `SUPLA_PCA9535` to use a PCA9535-compatible XL9535 module. In **I/O
Expanders**, select **XL9535 / PCA9535**, its I2C bus and the 7-bit address
selected by A0/A1/A2 (`0x20`–`0x27`). Assign SDA/SCL through **GPIO Parameters**.
No additional library is required. Existing relay, roller shutter, HVAC,
button and binary-input functions use the same channel allocation and
validation as other digital expanders, subject to their firmware flags.

Pins P0–P7 map to IO0_0–IO0_7; P8–P15 map to IO1_0–IO1_7. Configure only pins
wired to relays on your 1/2/4/8/16-relay board. The photograph alone does not
establish the relay-to-pin order, address jumper positions or active level;
verify these on your module. Choose **LOW** for active-low relays and **HIGH**
for active-high relays. The driver preloads inactive output levels before
enabling output direction; unused pins remain inputs. PCA9535 has no internal
input pull-ups: buttons and binary inputs need external bias resistors even
when their logical mode requests a pull-up. INT is not used; inputs are polled.
Register layout follows the [NXP PCA9535 datasheet](https://www.nxp.com/docs/en/data-sheet/PCA9535_PCA9535C.pdf).

JSON import accepts `"type":"PCA9535"` or `"type":"XL9535"`; export always
uses `"PCA9535"`. Address and bus are configured, not auto-detected. Existing
backup/restore includes the unchanged `/supla/ioExpanders` path. No new keys
or blob version are added: the existing variable-length blob costs
`3 + 4 * devices + 6 * pins` bytes plus up to two allocation-history bytes
(13–15 B for one device/one pin, at most 433 B
for 5 devices/68 pins), using one existing KeyValue entry. The adapter adds
one small runtime object per configured PCA9535, with two 16-bit state masks
and two status flags; no fixed per-pin storage or new library is added.

### PCF8575 and a second I2C bus

`SUPLA_PCF8575` enables the 16-pin PCF8575 adapter; it requires the existing
`SUPLA_I2C` configuration support. No additional library dependency is needed.
The adapter uses SuplaDevice `Supla::Io::Base`, so existing relay, button and
binary sensor classes continue to handle channels.

On ESP32 variants whose Arduino core exposes `Wire1`, set the GPIO I2C SDA/SCL
group number to **1** for the first bus and **2** for the second. Select
**I2C bus** on the expander page, or add `"bus":0` / `"bus":1` to its JSON
record. Omitted bus means 0. GPIO template IDs are 608/640 for first SCL/SDA
and 609/641 for second SCL/SDA. ESP8266 and ESP32 variants without Wire1
reject bus 1. The two buses must use distinct SDA/SCL pins. Sensor and OLED
configuration continues to use the first bus; this extension selects buses
for expanders only.

Examples for classic ESP32: `examples/boneio_24_gpio_expanders.json` and
`examples/boneio_32_gpio_expanders.json` include local I2C GPIO and all relay,
button and binary-input mappings. `examples/boneio_32_rollers_gpio_expanders.json`
provides the 16-roller variant. OLED and additional sensors are not included.

The existing blob path and key are unchanged. New saves use blob version 2:
`3 + 4 * devices + 6 * pins` bytes, 13 B for one device/one pin and up to
431 B for 5 devices/68 pins. Version 1 remains readable with bus 0; loading
does not rewrite it. Older firmware cannot read a version 2 blob. Device
metadata grows by 5 B at maximum; runtime allocates one PCF8575 object per
configured PCF8575. Wire1 buffers are allocated by the Arduino core when the
second bus starts, only if a configured expander needs it.

`SUPLA_CALCULATED_SENSORS` enables **Hardware → Thermal comfort**.
Configure up to eight sets of temperature and humidity sources. Enable **Dew
point**, **Heat index**, or both in each set; disable both to remove a set.
Save before adding another set, and restart to apply changes. Each enabled
calculation uses its own SUPLA temperature channel and is available in the
TFT source selector.
If either source is unavailable, the result is unavailable. The Magnus
approximation uses Alduchov–Eskridge coefficients 17.625 and 243.04 °C over
water; both air temperature and dew point are limited to −40…50 °C. The heat
index follows the NWS algorithm, accepts 0–100% relative humidity and air
temperatures from −40 to 50 °C, and does not account for wind or sunlight.
Sources: [Alduchov and Eskridge (1996)](https://journals.ametsoc.org/view/journals/apme/35/4/1520-0450_1996_035_0601_imfaos_2_0_co_2.xml)
and [NWS heat index equation](https://www.wpc.ncep.noaa.gov/html/heatindex_equation.shtml).
One versioned blob stores only configured sets: 1 byte plus 4 bytes per set,
up to 33 bytes. No blob is stored when all results are disabled. The
`/supla/calcSens1` path is included in backups.

`SUPLA_VIRTUAL_RELAY` (requires `SUPLA_RELAY`) enables **Virtual Relays** in
**I/O Parameters → Additional**. Set **Number of virtual relays** and save.
Each relay has a **Startup state** (**OFF**, **ON**, or **Restore** by default).
With `SUPLA_BUTTON`, set **Device group** to the same number (1–64) as the
button in **GPIO Functions** for local control. A button can control physical
and virtual relays in the same group. **None** (the default) leaves the relay
unassigned. Save and restart to apply changes. Reducing the count removes
entries from the end of the list. Remaining channels retain their numbers.

Virtual relays use the original `Supla::Control::VirtualRelay`, with no GPIO.
They support SUPLA Cloud ON/OFF and are registered as targets of existing
Local Control and output conditions when the corresponding flags are enabled.
Channels are allocated first from `BASE_RELAY` (0-15), then from
`BASE_SENSOR_COMMON` (97-111), checking other configured and active channels.
Physical relays retain their limits of 8 on ESP8266 and 16 on ESP32.
Virtual relays do not occupy `config.channels` or the physical relay map.
The maximum count follows the two pools and available channels and RAM.

The `vRelay2` blob stores two bytes per configured relay. The first byte holds
the channel index and startup state. The second holds the group (0 for none).
Storage uses `/supla-dev.cfg` for up to 15 relays and `/supla/vRelay2` for 16
or more. Backup and restore cover both. An empty list removes the key.
Settings are written once at the end of the form; invalid count changes do not
add any relays. If a storage write fails, editing is disabled until a restart
reloads the saved configuration.
Reconfigure virtual relays after upgrading from `vRelay1`. Disabling the flag
stops creating virtual objects and hides the section.

**Restore** uses only the standard SUPLA state storage. Adding, removing or
reordering channels may invalidate or change interpretation of saved states,
including other channels sharing the state stream. No snapshots or custom
state restoration are used to bypass this library limitation.

**Startup state** is available in **Relay Parameters** in the existing
**I/O Parameters** form, with its shared **Save** button, when relay, lighting or GPIO expander
support is enabled. No separate startup flag is required. Restart after saving.
Each local relay or PWM lighting
channel (dimmer, RGB, RGBW, CCT and RGB+CCT) has **OFF**, **ON** and **Restore**.
The same settings apply to PCF8574/MCP23017 relays and PCA9685 lighting.
Existing configurations default to **Restore**.

**OFF** disables the output; **ON** enables it, retaining the last nonzero
lighting brightness, color and white temperature. Without saved active lighting
settings, **ON** uses white at 20% brightness (RGB-only channels use RGB white). **Restore** restores the saved
ON/OFF state and lighting settings. SUPLA saves states separately from startup
configuration, using its existing delayed EEPROM writes and change detection.
Startup mode occupies existing bits in the channel's output-only `buttonType`
field or the expander pin's `flags`, without additional records or an `outStart`
blob. For grouped lighting, the first output record stores the logical channel's
mode. The GPIO channel type, polarity and pull-up bits remain unchanged.
A power failure before the delayed write restores the previous saved state;
the latest changes cannot be guaranteed without power hold-up hardware.
Local motion/central inputs, output protection, thermostat control and explicit
Cloud commands continue to control outputs. Restore retains SUPLA's countdown
and impulse-function safety behavior; forced OFF/ON does not resume a saved
countdown. Roller shutter motors and thermostat outputs are excluded.

### Wake-on-LAN (`SUPLA_WAKE_ON_LAN`)

In **Connectivity → Network services → Wake-on-LAN**, enter the MAC addresses of up to eight
computers and optional channel names (up to 23 UTF-8 bytes each). Save and restart.
SUPLA registers a separate gateway lock (wicket gate) channel for each computer.
Activating it sends a UDP magic packet to port 9 on the local IPv4 network and
ends the activation after two seconds. Waking requires support and configuration
on the target computer. Clear a MAC address to remove the corresponding channel.
Existing single-computer configurations must be entered again.

The versioned `wol` setting in `/supla-dev.cfg` stores only configured computers
and uses 1 byte plus 8–31 bytes per computer (up to 249 bytes). It is included
in full backups. Clearing all MAC addresses removes the setting.

## ESP_SSLClient na ESP32

W builderze opcja eksperymentalna **ESP_SSLClient (TLS)** jest domyślnie wyłączona.
W PlatformIO steruje nią flaga `-D SUPLA_ESP_SSLCLIENT` w sekcji `[common_esp32_flags]`.
Opcja dotyczy połączeń TLS 1.2 z SUPLA oraz HTTPS w Lua, Direct Links
i aktualizacjach. MQTT korzysta ze standardowego transportu ESP-MQTT z mbedTLS.

Jeśli po starcie zegar jest nieustawiony, urządzenie przed sprawdzeniem
certyfikatu pobiera czas przez SNTP (`pool.ntp.org`, zapasowo `time.nist.gov`).
Połączenie SUPLA czeka na czas bez zatrzymywania pracy urządzenia.
Przy braku synchronizacji sprawdź dostęp do DNS i portu UDP 123.

Podczas uzgadniania TLS z SUPLA każda udana wysyłka lub odbiór danych
odświeża limit bezczynności (domyślnie 3 s). Całe uzgadnianie może trwać do 10 s.

Bufory odbioru i wysyłania mają odpowiednio 1024/512 B dla SUPLA,
4096/512 B dla połączeń SUPLA na porcie 443 (w tym automatycznego wykrywania
serwera), Lua i Direct Links oraz 16384/512 B dla aktualizacji.
To rozmiary buforów danych. Samo połączenie wymaga dodatkowej pamięci.
Jeśli serwer wysyła większe rekordy TLS, połączenie może się nie udać.
Wyłączenie opcji przy kolejnej kompilacji przywraca domyślną obsługę TLS.

## Lokalne skrypty Lua

W builderze dla ESP32, S2, S3, C3, C5 lub C6 zaznacz **Skrypty Lua**.
W PlatformIO odkomentuj `-D SUPLA_LUA` w sekcji
`[common_esp32_flags]`. Do sterowania przekaźnikami GPIO potrzebna jest
także flaga `SUPLA_RELAY`. Po uruchomieniu urządzenia otwórz **Integracje →
Skrypty Lua**.

W zakładce **Skrypt** znajdziesz edytor z ostatnio zapisanym kodem.
Instrukcja i limity Lua są też dostępne w komunikacie po włączeniu opcji **Skrypty Lua** w Builderze.

1. W zakładce **Kanały** wyszukaj kanał po dokładnym numerze (np. `#2`),
   nazwie, źródle (np. `Zigbee` lub `Ekspander`) albo polu (np. `state`).
   **Kopiuj kanały i przykłady dla ChatGPT** kopiuje także kanały ukryte przez filtr.
   Lista zawiera nazwy, pola, uprawnienia i powiązania, bez bieżących pomiarów.
   Tekst zawiera też zasady pisania skryptów, przykłady symulacji i przykłady
   Lua w komentarzach. Wklej go do ChatGPT i opisz, co ma robić skrypt.
   W jednym skrypcie użyj najwyżej 16 powiązań i 16 subskrypcji zdarzeń.
   Aby użyć pojedynczego kanału, rozwiń wiersz i wybierz **Wstaw do edytora** lub **Kopiuj
   odwołanie**. Wstawianie dodaje `nx.bind` na początku skryptu. Dopasuj nazwę
   aliasu do skryptu. Czwarty argument `true` daje skryptowi prawo wysłania
   polecenia do wskazanego przekaźnika GPIO, ekspandera lub przekaźnika
   wirtualnego (`SUPLA_VIRTUAL_RELAY`). Na ekspanderach
   Lua obsługuje przekaźniki (`state`, odczyt i sterowanie) oraz wejścia
   binarne (`open`, tylko odczyt). Przy `SUPLA_RGBW` skrypt odczytuje także
   `state` lokalnych ściemniaczy i kanałów RGBW na GPIO lub PCA9685
   (`SUPLA_PCA9685`). Kanały RGBW są tylko do odczytu. Ich `state`
   ma wartość `true`, gdy włączony jest kolor lub biel.
   Token zależy od urządzenia i
   konfiguracji kanałów. Po przeniesieniu skryptu sprawdź każde powiązanie.
   Przy włączonym `SUPLA_ZIGBEE` Lua odczytuje również zarejestrowane kanały
   Zigbee temperatury, wilgotności, czujników binarnych, przekaźników i liczników
   energii. Po wymianie urządzenia Zigbee skopiuj nowe powiązanie. Pole `state`
   to stan przekaźnika, ściemniacza lub RGBW (`true` oznacza włączony, `false` wyłączony).
   Brak odczytu oznaczono jako `nil`. **Odśwież wynik** aktualizuje też pomiary.
   Kanały Linków bezpośrednich są dostępne do odczytu. Ciśnienie, odległość,
   głębokość i pomiary ogólne, w tym przeliczony odczyt licznika impulsów,
   udostępniają pole `value` bez numeru fazy.
2. Wklej skrypt i wybierz **Zapisz i uruchom**. Przycisk **Sprawdź** służy
   do opcjonalnej weryfikacji bez zapisu. Wynik pojawia się automatycznie.
   Jeśli przetwarzanie trwa dłużej, użyj przycisku **Odśwież wynik**.
   Opcjonalna zakładka **Symulacja** pozwala przetestować kod bez sterowania
   urządzeniami i wysyłania powiadomień. Każdy wiersz ma format
   `alias pole faza wartość`. Wpisz `0` dla pól bez fazy lub `1`–`3` dla
   pomiarów prądu, napięcia i mocy czynnej. Możesz podać `nil`, `true` lub
   `false`. Czas drugiego odczytu pozwala sprawdzić timery z tym samym
   zestawem danych.
3. Opcja **Uruchamiaj automatycznie po restarcie urządzenia** jest domyślnie
   zaznaczona, również dla skryptów zapisanych przed dodaniem tej opcji.
   **Zapisz i uruchom** zatrzymuje działający skrypt przed sprawdzeniem
   nowego na urządzeniu. Po udanej próbie zapisuje kod i ustawienie autostartu.
   **Zatrzymaj** zatrzymuje bieżące wykonanie i pozostawia ustawienie bez zmian.
   Aby wyłączyć autostart, odznacz opcję i wybierz **Zapisz i uruchom**.
   Kopia zapasowa zawiera ustawienie każdej wersji. Po restarcie urządzenie
   sprawdza powiązania i uruchamia tylko bieżącą wersję z włączonym autostartem.

W [przykładzie Q](examples/lua/q-heating-pump.lua) dwa termostaty (`SUPLA_HVAC`)
sterują osobnym przekaźnikiem pompy. Pole `heating` wskazuje aktywne grzanie.
Samo wybranie trybu HEAT nie oznacza, że termostat grzeje. Pompa włącza się,
gdy grzeje choć jedna strefa, i wyłącza się po dwóch odczytach `false`.
W symulacji wpisz w osobnych wierszach `heat1 heating 0 true` i `heat2 heating 0 false`.

[Przykład R](examples/lua/r-buttons.lua) pokazuje stan dwóch lokalnych przycisków
(`SUPLA_BUTTON`) i ostatnie zdarzenie. Pole `pressed` zwraca `true` podczas
wciśnięcia. Zdarzenie `change` reaguje na zmiany próbkowanego stanu. Do krótkich
naciśnięć użyj `click`, `double_click` lub `hold`. Rozpoznawanie zależy od typu
i ustawień przycisku. Przytrzymanie wywołuje `hold` raz na naciśnięcie.
W symulacji wpisz `btn1 pressed 0 false`, `btn2 pressed 0 false` i
`btn1 double_click 0 true` w osobnych wierszach. Podaj najwyżej jedno
zdarzenie na przycisk. Oba przykłady wymagają podmiany numerów i tokenów
z zakładki **Kanały**. Termostaty i przyciski są tylko do odczytu.

W [przykładzie F](examples/lua/f-dimmer-relay.lua) jeden przekaźnik zasila siedem
ściemniaczy. Z zakładki **Kanały** skopiuj numery i tokeny do ośmiu wywołań
`nx.bind`. Źródłem może być również kanał RGBW. Zachowaj aliasy `d1`–`d7`
oraz `x` i nadaj prawo sterowania tylko przekaźnikowi `x`. Przy starcie i po
zmianie stanu źródła skrypt włącza przekaźnik, gdy choć jeden kanał jest
włączony. Wyłącza go dopiero po
otrzymaniu siedmiu odczytów `false`. Brak odczytu (`nil`) wstrzymuje wyłączenie.

W [przykładzie A](examples/lua/a-current.lua) użyj danych `licznik current 1
10.01`. W [przykładzie B](examples/lua/b-combined.lua) wpisz `licznik power 1
1801`, `sonda temperature 0 69` i `kontakt open 0 true` w osobnych
wierszach. Oba przykłady pokazują decyzje ochronne wyłącznie w symulacji.
W [przykładzie C](examples/lua/c-delay.lua) wpisz `nawilzacz state 0 true`
i `wilgotnosc humidity 0 56` oraz ustaw drugi odczyt na 20 000 ms.
Przed uruchomieniem C na urządzeniu zastąp pierwsze trzy wiersze wiązaniami
skopiowanymi z jego listy kanałów.

Skrypty narzucające decyzje `nx.protect` są odrzucane przy próbie uruchomienia
na sprzęcie. Do ochrony sprzętu nadal służą istniejące mechanizmy NX i
zabezpieczenia elektryczne. Aby wycofać funkcję, zatrzymaj skrypt, zachowaj
kopię ustawień i wyłącz `SUPLA_LUA` przy następnej kompilacji.

### Powiadomienia SUPLA z Lua

Użyj `nx.notify(tytuł, treść)` w funkcji `nx.on_start`, `nx.on` lub
`nx.after`. Powiadomienie jest przypisane do urządzenia w SUPLA Cloud.
Dźwiękiem zarządza serwer. Przykład wysyła powiadomienie po uruchomieniu
skryptu.

```lua
nx.on_start(function()
  nx.notify("GUI Generic NX", "Skrypt automatyzacji został uruchomiony.")
end)
```

Tytuł może mieć 1–100 bajtów, a treść 1–255 bajtów. W UTF-8 polskie znaki
zajmują więcej niż jeden bajt. Wynik `true` oznacza przyjęcie do kolejki,
a `false` zajęte miejsce w bieżącej porcji wykonania lub brak pamięci na
powiadomienie. Wynik próby wysłania
jest widoczny na stronie Lua. Urządzenie wykonuje maksymalnie jedną próbę
na minutę. Wymaga połączenia z SUPLA Cloud i pomija powiadomienia offline.
Symulacja wyświetla planowane powiadomienie.

### Harmonogram odbioru odpadów w Lua

Na ESP32 z `SUPLA_LUA` wklej [przykład G](examples/lua/g-odpady.lua) w **Integracje → Skrypty Lua**.
Zmień miejscowość, gminę, ulicę, numer domu, fragment nazwy wariantu zabudowy
(`jedn` lub `wielo`) i godzinę. Wpisz nazwy dokładnie jak w EcoHarmonogramie.
Jeśli miejscowość nie ma ulic, powtórz jej nazwę. Skrypt przesyła podany adres
do ecoharmonogram.pl przez HTTPS. Przy niejednoznacznym adresie sprawdź wynik na stronie Lua.

Skrypt sprawdza czas co 5 minut. Od 18:00 do końca dnia pobiera plan na jutro
i łączy rodzaje odpadów w jedno powiadomienie SUPLA. Po błędzie pobierania
ponawia próbę przy kolejnym sprawdzeniu. Po restarcie przypomnienie może się
powtórzyć. Symulacja nie wykonuje zapytań sieciowych.

- `nx.time()` zwraca `nil` przed synchronizacją, później tabelę z polami
  `date` (RRRR-MM-DD), `year`, `month`, `day`, `hour` i `min`. Argument
  `nx.time(1)` przesuwa datę o jeden dzień i zachowuje bieżącą godzinę.
- `nx.http(url, formularz, funkcja)` zleca jedno zapytanie HTTPS w tle.
  `nil` zamiast formularza wybiera GET, tekst wybiera POST typu
  `application/x-www-form-urlencoded`. Koduj wartości przez `nx.urlencode(wartość)`.
  Limity wynoszą 512 bajtów URL, 1024 bajty formularza i 16 KiB odpowiedzi.
  Wynik `true` oznacza przyjęcie zapytania, a `false` jego odrzucenie.
  Przez pierwsze 30 sekund od przyjęcia zapytania `nx.http` może czekać
  na adres IP bez blokowania skryptu. W tym samym czasie klient ESP-IDF
  ponawia GET po błędzie DNS (`0x8001`), rozpoczynając kolejne próby
  w odstępach co najmniej 5 sekund. POST nie jest ponawiany.
  Po odebraniu odpowiedzi Lua wywołuje `funkcja(kod, tekst)`, również
  dla kodów HTTP 4xx i 5xx.
  Przy błędzie wywołuje `funkcja(0, nil, przyczyna)` i pokazuje przyczynę
  w wyniku skryptu. Tekst zawiera kod błędu `esp_http_client` i dostępne
  szczegóły TLS lub opis problemu lokalnego, np. przekroczenia limitu
  odpowiedzi. Z opcją `SUPLA_ESP_SSLCLIENT` zamiast kodów ESP-IDF
  wyświetlany jest opis i kod błędu połączenia lub kod `HTTPClient`.
  Przy tej opcji oczekiwanie na ustawienie zegara wlicza się w ten sam
  limit 30 sekund. Jeśli zegar nadal nie jest ustawiony po uzyskaniu
  adresu IP i upływie limitu, Lua otrzymuje kod 0 i przyczynę
  `waiting for clock sync (53)`.
  Na przykład `TLS record too large (6)` oznacza, że rekord TLS
  nie zmieścił się w buforze odbiorczym.
  Przekierowania są wyłączone.
- `nx.json_decode(tekst)` odczytuje JSON do 8 poziomów i 1024 przecinków poza napisami.
  Błąd daje `nil`. Wariant `nx.json_decode(tekst, "schedules", "month", 12)`
  kopiuje do Lua tylko pozycje tablicy `schedules` z tekstowym polem `month`
  równym `"12"`. Pozostałe pola dokumentu zachowuje. `nx.contains(tekst, fragment)`
  wyszukuje dosłowny fragment z uwzględnieniem wielkości liter.

### Test HTTPS w Lua

[Przykład O](examples/lua/o-https.lua) sprawdza połączenia z Open-Meteo
(`M`, pogoda dla Krakowa) i EcoHarmonogramem (`E`). Pierwsza próba zaczyna się
po 30 s, a kolejna 60 s po zakończeniu poprzedniej. `X` oznacza, że zapytania
nie zlecono. Przy dwóch błędach skrypt pokazuje drugi opis po 30 s.

## Output protection

`SUPLA_OUTPUT_PROTECTION` enables a small **Basic output protection** section
on the I/O Parameters page. A rule turns an output off when local temperature,
phase 1 current, active power, or voltage exceeds its threshold. Invalid measurements
also turn the output off. Rules trigger on entering the matching range and do
not prevent someone from manually turning the output on again. Only configured
rules are stored: one key, a two-byte header, and seven bytes per rule.
Selecting **All relays** turns every registered relay off above the threshold
and on below it, including relays that were previously off. It also turns them
off for an invalid measurement. Shutters and lighting outputs are excluded.
When a current threshold turns a relay off, its Supla channel reports the
overcurrent cutoff flag. Power protection has no equivalent Supla flag.
Form labels name the GPIO function and pin; the Supla channel number appears
in square brackets, for example `Relay / GPIO 5 [45]`. Sensors without a GPIO
show the measurement name and channel number in brackets.

`SUPLA_OUTPUT_CONDITIONS` adds one **Advanced output rules** section to the
same page. Select an output, a source (measurement, relay, binary input or
button), a source event and an ON/OFF action. Delay defaults to 0 seconds.
For relay, binary input and button sources, a second measurement may be
selected as an optional condition. The action runs after the delay and when
that measurement is above or below its threshold; invalid readings keep it
pending. The opposite relay or binary-input transition cancels a pending
action. Zigbee motion sensors with a SUPLA channel appear as "Zigbee motion"
and support ON/OFF events. Zigbee buttons with a SUPLA channel appear as
"Zigbee button" and support Pressing 1x, Pressing 2x and hold. Other button
events include press and release. A delayed
measurement-source rule is cancelled when its source crosses back over the
threshold. Delayed actions start on a source event, not on restart. The same
relay may be the source and output, for example to switch it off after it
turns on. **Follow source state** adds separate immediate ON and OFF rules;
each can be removed individually and replaced with a delayed rule.

Advanced timing uses SuplaDevice's periodic `onTimer()` callback; it creates
no extra channel. Basic protection rules use `outProtect` in both variants;
advanced rules use `outConds`. Only configured rules are stored. Backup and
restore include both keys, so basic protection remains
available after enabling or disabling the advanced flag.
Advanced rules saved earlier under `outProtect` are not imported into `outConds`.
The advanced-rule format is version 4; earlier `outConds` configurations must
be entered again.
The page has one Save button; remove a rule and add its replacement to edit it.
Changing GPIO assignments on the main page restarts the device so the I/O
Parameters page shows the updated outputs.

## I/O expanders

With `SUPLA_HVAC`, **HVAC thermostat output** is available in the pin
function list on the I/O Expanders page.
Select it for a free expander pin to create a thermostat. A pin has one function;
changing an existing input/output function replaces it. The existing inversion
setting selects output polarity (default Active HIGH, inverted Active LOW).
Saving restarts the device. An expander missing at startup disables its HVAC
channel and produces a SUPLA error log; reconnect it and restart to restore HVAC.
Digital relay and roller shutter outputs use the same startup availability
check and remain disabled when their expander is missing. Configuration can
be saved while hardware is disconnected; availability is checked at startup.
PCA9685 thermostat outputs operate in digital ON/OFF mode. Local HVAC GPIO assignment remains on the main
GPIO page. Both sources share the limit of 2 thermostats on ESP8266 / 6 on ESP32.
Each thermostat currently has one control output. Expander HVAC uses the
existing compact `ioExpanders` blob and is included in backup/restore.
Firmware without this feature cannot load an expander blob containing HVAC
pin functions; remove those functions before downgrading.

`SUPLA_PCF8574` enables PCF8574/A expanders, `SUPLA_MCP23017` enables
MCP23017 expanders, and `SUPLA_PCA9685` enables the 16-channel PCA9685 PWM
controller. When any flag is enabled, the **I/O Expanders** page is
available in the configuration interface. Configure the I2C SDA and SCL pins
on the device GPIO page first, then select each expander type, its I2C address,
and the function of each used pin. Supported pin functions are relay, button,
and binary sensor. With `SUPLA_ROLLERSHUTTER`, the roller shutter motor UP and
DOWN functions are also available. Assign one UP and one DOWN output to the
same non-zero group to create a roller shutter. The outputs may be located on
different expanders. Saving the page restarts the device.

With `SUPLA_PCA9685`, relay and roller shutter outputs use digital ON/OFF
control. Choose the active level required by the external relay module. With `SUPLA_RGBW`,
you can also select Red, Green, Blue, Warm white or Cold white. All outputs
of one light use the same non-zero group. A single output creates a Dimmer,
two white outputs create CCT, and a full Red/Green/Blue set creates RGB.
A full RGB set with one white output creates RGBW, and with both white
outputs creates RGBCCT.

With `SUPLA_RGBW`, open the **Lighting** tab under **I/O Parameters** to
set the minimum and maximum brightness per SUPLA lighting channel. RGB and
white have separate ranges on channels that support both. The default range
is 0–100%, and 0% on the SUPLA slider still turns the light off.
PWM frequency is shared by GPIO lighting outputs and defaults to 500 Hz.
Each PCA9685 has its own setting (24–1526 Hz, default 1000 Hz), shared by
all outputs on that chip. Save and restart to apply the settings.

The **Lighting** tab also has shared dimming settings for all local lights.
For a momentary button assigned to the light's device group, set the hold
repeat interval (10–250 ms, default 35 ms), the brightness step (1–100
percentage points, default 1), and the pause at minimum and maximum brightness
before reversing direction (0–65535 ms, default 750 ms). The fade duration is
0–65535 ms (default 500 ms). Set it to 0 for immediate transitions. A button
configured to enter setup mode on hold keeps that behavior.

The Device group list links outputs and buttons to a device. PCF8574 and
MCP23017 pins are marked as Button and assigned to a group on the I/O
Expanders page, while their type and function are configured together with
GPIO buttons on the Buttons page.
A GPIO, PCF8574 or MCP23017 button controls PCA9685 lighting when both use the
same group.

Groups work across GPIO and all supported expanders. A GPIO button can control
a PCF8574 or MCP23017 relay, and an expander button can control a GPIO relay or
lighting output. Roller shutters use the dedicated Roller shutter Up and Down
button functions so the direction remains explicit.

Only configured expanders and pins are stored. Expander addresses and SUPLA
channel numbers must be unique.

Expanders prefer the following channel ranges. When the preferred range is full,
allocation searches other ranges in ascending order, skipping occupied and retired
numbers. Channels 64-73 remain reserved for DS buses and are not borrowed by
expander outputs or inputs.

| Function | Preferred channel numbers | Primary capacity |
| --- | --- | --- |
| Relay / roller shutter / RGB / CCT / dimmer / HVAC | 0-31 | 32 shared |
| Button / action trigger / binary sensor | 32-63 | 32 shared |
| DS18B20 bus reservation (new assignments with expanders configured) | 64-73 | 10 |
| Other sensors (new assignments with expanders configured) | 74-127 | 54 shared |

Buttons and binary sensors use one input pool, matching the configurable
function of each physical input. There are no separate per-type limits or
spare ranges. The primary pool holds 32 input channels, with additional channels
borrowed from free ranges when needed, within the existing limit of 68 configured
expander pins in total, including outputs. Occupied GPIO and I2C channel numbers
are skipped. Unused pins create no configuration entries.

Panel MINUS, PLUS and OK roles must be unique across GPIO and expander buttons.
The complete form is validated before saving; a duplicate role rejects the
expander changes instead of writing a partially processed configuration.

Relays, roller shutters, lighting groups and HVAC share the output pool. Each
relay, roller shutter, RGB/CCT/dimmer group or HVAC uses one SUPLA channel. HVAC
retains its shared limit of 2 thermostats on ESP8266 / 6 on ESP32. A roller shutter
uses two physical outputs and a lighting group uses the outputs of its colors;
these outputs are not also configured as relays. Mixing these functions does
not reserve a separate channel pool for each output type.

Existing channel numbers remain stable when adding or removing pins. A new
channel uses the next never-used available number in its preferred pool, then
borrows a free number from another range if needed;
deleting a channel or changing its type does not release its old number. For
example, changing a button to a binary sensor allocates a new input number.
Other features' occupied numbers are skipped. Numbers below each pool's cursor
remain reserved, including any skipped numbers. New assignments take
effect after restarting the device. Loading existing configuration does not
renumber its channels.

The GUI groups channel readings by type: relays, roller shutters, RGB/CCT/dimmer
groups, HVAC, buttons, binary sensors and other channels. Within each group it
displays channel numbers in ascending order. Display grouping does not change
SUPLA channel numbers or the ordering in Cloud or mobile clients.

Reservation history uses up to two optional bytes in version 4 of the existing
`ioExpanders` blob (maximum 433 bytes; no new configuration keys). Only the
cursors of numeric ranges that have been used are stored, with one byte for
0-31 and one for 32-127, including channels borrowed from another pool.
Versions 1-3 remain readable without changing their channel numbers.
The cursors also account for legacy channel numbers already present in each
numeric range. For example, a legacy channel 127 makes the input cursor 128,
so further expander channels can only use never-used numbers below 32.
The JSON fields `EXPANDER_NEXT_OUTPUT` and `EXPANDER_NEXT_INPUT` preserve both cursors
during template export and import, including when all expanders have been
removed. Native backup and restore preserve the same blob. A full preferred
pool allows borrowing from other ranges; an allocation error occurs only when
no eligible number remains. Deleted and skipped numbers below the cursors
are not reused. Reclaiming these numbers requires
clearing the configuration and reconciling the device in SUPLA Cloud; an
ordinary save, restart or template import does not reset reservation history.
Valid reservation history is retained even when active expander settings fail
startup validation. Unreadable or malformed existing configuration blocks new
channel allocation until the configuration is recovered or cleared.

Local GPIO retains its existing primary ranges, except that with configured
expanders, new local binary sensors share the input pool 32-63 to avoid the DS
reservation 64-73. Existing assignments are preserved. With configured expanders,
an exhausted local GPIO range also falls back to other free ranges. For example,
32 expander relays can occupy 0-31 and the next local relay can use 32 if free.
Without configured expanders, the existing GPIO and sensor allocation rules
remain unchanged, including 43-52 for DS sensors. Virtual relays are unchanged.
With at least one
configured expander, new DS bus assignments reserve 64-73; other new sensor
assignments use 74-127, including temperature sensors with a single channel,
humidity, pressure, meters and general purpose measurements. When a preferred
sensor range is full, a free range can be borrowed as well. A DS bus requires
10 consecutive free numbers; other sensors do not borrow its 64-73 reservation.
Existing sensor numbers are preserved; adding an expander does not migrate them.
When importing GPIO and expanders together, new sensor assignments use the
imported expander layout even if no expander was configured before the import.
All features share the same SUPLA channel namespace. Numbers occupied by GPIO,
sensors, virtual relays or Zigbee are skipped, so the capacities above assume
the range is otherwise free; occupied numbers can create gaps and reduce the
available expander capacity. Unused channel numbers do not create configuration
entries. Existing channel assignments are not migrated; reconfigure expanders
to use this layout.

`SUPLA_PZEM` enables PZEM-004T v3 meters. Select matching PZEM TX/RX 1F
functions for a single-phase meter, or matching PZEM TX/RX 3F functions for
three meters on one RX/TX pair. Set the three meter addresses to 0x01,
0x02 and 0x03 before connecting them to the shared serial bus. Tasmota
templates use the same PZEM pin codes for both modes; importing a template
selects 1F by default. Select 3F manually in GPIO Functions if needed.

### SDM Modbus energy meters

Enable `SUPLA_SDM` for experimental Modbus RTU support. Use one RS-485
adapter with automatic direction control. Assign **SDM RX** and **SDM TX**
in **GPIO Functions**. ESP32 uses the shared hardware UART. ESP8266 uses
software serial. Avoid pins used by serial logging.

Open **SDM Modbus 1F / 3F**. Match the baud rate and UART format to every
meter on the bus. The defaults are 9600 bit/s, 8N1 and a two-second pause
between successful reads of each meter. Actual cycle time also depends on
bus speed and the number of meters. The driver reads input registers using
function 04 and expects IEEE 754 floats with the high word first.

Add up to nine meters in order. Set unique addresses from 1 to 247 on
the meters before connecting them. NX reads measurements without writing to the meters.

| Model | SUPLA channels |
|---|---|
| SDM120-Modbus, SDM220-Modbus, SDM230-Modbus | One single-phase meter |
| SDM220-Standard | One single-phase meter for active and reactive energy in both directions |
| DDM18SD | One single-phase meter for voltage, current, active and reactive power, power factor, frequency and imported active and reactive energy |
| SDM630-Modbus V2, SDM630MCT V2 (3P4W) | One three-phase meter with per-phase import and export |
| SDM72D-M V1 (W + 2 x kWh) | Original layout with total active power and two general purpose meters for imported and exported kWh |
| SDM72D-M V1 (3F, history) | One electricity meter for total active power and energy in both directions, plus the same two kWh channels |
| SDM72D-M V2 | One three-phase electricity meter for instantaneous phase readings and energy in both directions, plus two general purpose kWh channels |

Use the main electricity meter channel for energy history. On SDM72D-M V2
and V1 with history, the meter reports only combined import and export.
SUPLA may display these totals under L1, with zero energy on L2 and L3.
V1 also reports combined power under L1. V2 power, current and voltage
remain separate per phase. NX labels combined readings as **Three-phase total**.
The two extra kWh channels repeat the same totals. Avoid counting them twice.
The firmware cannot reconstruct earlier intervals or infer vector balancing.
Switching V1 to the history profile requires confirmation because it changes
the type of the first channel. All three channel numbers stay the same.

Select SDM220-Standard for the energy-only register map starting at 30073.
The DDM18SD profile uses the FC04 map with active energy at offset 0x0100
and reactive energy at 0x0400. Check parity on the meter, as some units
require 8E1. All meters on the bus must share the same serial settings.
For SDM630MCT V2 set the transformer ratio on the meter. NX uses the reported
values directly. The SUPLA current field supports up to 655.35 A per phase.

Channels are consecutive starting at the RX assignment. Keep the order
when editing existing meters to preserve channel history. A change to the
phase count, channel layout or energy-only mode requires confirmation because
existing output protection rules may lose their source. Save once and use
the shared restart button. **Diagnostics** shows the running configuration,
sample age, errors, CRC failures and timeouts. **Read now** requests a new
cycle. Channel readings use the last complete sample. L1 output conditions
require a model that measures the corresponding phase value. A failed read
marks that meter offline, invalidates instantaneous measurements for output
protection rules and schedules a retry.
Energy totals come from the physical meter and survive an ESP restart.

### NTC 10K thermistor

Enable `-D SUPLA_NTC10K` or select **NTC 10K thermistor** under **Analog
measurement** in the builder. Assign **NTC 10K** in GPIO Parameters to A0
on ESP8266 or an ADC1 pin on ESP32. Save and restart. Each input creates
one SUPLA thermometer channel in °C. Template codes 4736–4743 select
groups 1–8. This works independently of `SUPLA_ADC`.

| Board template | Input | Series resistor | Beta |
| --- | --- | --- | --- |
| Shelly Plus 2PM PCB v0.1.9 | GPIO35 | 10 kΩ | 3350 K |
| Shelly 2PM Gen3 | GPIO4 | 10 kΩ | 4000 K |
| Shelly 2PM Gen4 | GPIO4 | 10 kΩ | 3350 K |
| Shelly 1PM / 2.5 (10 kOhm NTC) | A0 | 32 kΩ | 3350 K |

The divider uses a fixed resistor to 3.3 V and a 10 kΩ NTC at 25 °C to
ground. The defaults above apply by chip family. ESP32-C3 uses 4000 K,
other chips use 3350 K. ESP8266 assumes a 32 kΩ resistor and 1000 mV
full scale at A0. ESP32 uses 10 kΩ and calibrated millivolts. Override
`SUPLA_NTC10K_BETA`, `SUPLA_NTC10K_SERIES_OHM`, `SUPLA_NTC10K_SUPPLY_MV`
or, on ESP8266, `SUPLA_NTC10K_ADC_RANGE_MV` at build time for other
dividers. These values apply to all inputs. Saturated ADC readings are
reported as unavailable.

Check the board revision and compare the reading with a reference thermometer.
The Shelly sensor measures internal temperature. Enabling it does not
automatically switch off the relays on overheating.

### Universal ADC input (KPOP)

Enable `SUPLA_ADC` in `platformio.ini`, select **ADC Pin** under GPIO Functions,
then open **ADC Pin** on the home page or follow the GPIO link to `/adc`.
Each input uses a general purpose
measurement channel from the shared KPOP pool (including its existing common
sensor fallback). Unit and display precision remain configurable in SUPLA Cloud.

Measurement and Calibration sections share the existing Save button. The default
is an arithmetic mean of 8 samples spread over 1000 ms, with raw ADC values
published unchanged. Sampling intervals accept 100–3600000 ms and 1–64 samples.
Set ADC1/Value1 and ADC2/Value2 for linear scaling; ADC1 must differ from ADC2.
Negative and fractional values, reversed scaling and optional clamping are supported.
**Get ADC** fetches the latest averaged reading into the selected calibration
point (rounded to an integer), without saving. Readings refresh from `/adc`.
Save validates all ADC fields; restart the
device to apply measurement settings.

ESP8266 supports A0 only. Check the board's physical voltage limit and divider;
raw values do not represent volts. ESP32 uses SDK pin mapping for the actual chip
and accepts ADC1 inputs only, avoiding ADC2/Wi-Fi conflicts. GPIO assignments are
shared with other functions, including ACS758 and resistor ladder buttons.
Arduino `analogRead()` can return zero on an ESP32 acquisition error; that API
does not distinguish such a failure from a valid zero reading.

Calibration is stored only for configured inputs, in one versioned `adcCfg1`
blob: 2 header bytes plus 19 bytes per input, including a
one-byte link to `ChannelConfig::group`. GPIO and SUPLA channel numbers are not
duplicated. The existing storage backend keeps one input in `/supla-dev.cfg`
and larger blobs in `/supla/adcCfg1`; both paths are covered by backup/restore.
JSON templates use GPIO
function 12000 and an optional `ADC` array of records:
`[gpio, ADC1, ADC2, Value1, Value2, intervalMs, samples, clamp0or1]`.
Removing an ADC assignment removes its record; removing all inputs removes the key.

### ACS758

`SUPLA_ACS758` enables the ACS758 50 A bidirectional module (40 mV/A at
5 V). Enable the flag and the `robtillaart/ACS712@0.4.1` dependency in
`platformio.ini`. Select **ACS758 DC** or **ACS758 AC RMS** in GPIO Functions.
ESP8266 uses A0; ESP32 variants use ADC1 pins. Each configured input creates
one SUPLA general purpose measurement (KPOP) channel in amperes. DC preserves
the current direction; AC reports the RMS of the AC component, excluding DC.
SUPLA Cloud provides the channel multiplier and added value for gain and
zero calibration. No additional sensor settings page is needed.

Power the module from 5 V and connect OUT through a voltage divider with
a common ground. Never connect its 5 V output directly to the ESP ADC.
Defaults assume a total divider ratio of 5 on ESP8266 (a 1 V ADC input)
and 2 on ESP32 (up to 2.5 V at the ADC). For example, use 40 kOhm / 10 kOhm
for a bare ESP8266 or 10 kOhm / 10 kOhm for ESP32. Include any divider
already present on the board when calculating the total ratio. Override
`SUPLA_ACS758_DIVIDER` to match the actual hardware and
`SUPLA_ACS758_ADC_RANGE_MV` for the ESP8266 ADC range (default 1000).
`SUPLA_ACS758_SUPPLY_MV` sets the sensor supply (default 5000); sensitivity
and the nominal zero point follow this supply. Verify the chip marking is
the bidirectional 50 A variant before using these defaults.

Samples are collected without waiting in the main loop, over one second.
AC RMS targets 50/60 Hz; it reports unavailable if fewer than 200 samples
are collected or a sampling gap exceeds 5 ms. Loop latency, ADC noise and
the ESP8266 Wi-Fi ADC caching limit accuracy; this is not a billing meter.
Calibrate DC at zero current, then with a known load; calibrate AC with a
known AC load. Tasmota template export has no ACS758 mapping; use the full
configuration backup to preserve these inputs.

The existing GPIO configuration blob retains its size and format. Native
SUPLA KPOP storage uses two keys per configured input: a 53-byte settings
blob and a one-byte configuration-change flag, 90 serialized bytes including
KeyValue headers. ESP8266 supports one input (90 bytes); ESP32 ADC1 supports
up to ten inputs depending on the board (900 bytes). A server-requested
channel-function change can additionally use the standard SUPLA function
key (22 bytes per channel). All these keys are inside `/supla-dev.cfg`,
already included in full backup/restore. The sampler adds approximately
72 bytes of state per configured input on 32-bit ESP targets, plus the
native KPOP object and its configuration storage; no sample array or unused
input records are allocated. Reusing the native grouped blob avoids a
second sensor configuration format and separate keys for each setting.

`SUPLA_CSE7761` enables the CSE7761 two-input power monitor. Select one
CSE7761 RX and one CSE7761 TX in GPIO Functions, using the MCU pin directions.
RX reserves two consecutive SUPLA channels for inputs A and B; TX reserves no
channel. Both meters share the voltage reading and have independent current,
signed active power, forward energy and reverse energy. No relay is required.
Tasmota GPIO codes 7296 (TX) and 7328 (RX) import/export symmetrically.
With `SUPLA_CSE7761`, select `CSE7761 RX - Sonoff Dual R3` for the Dual R3:
both inputs use absolute active power before publishing and energy integration.
The regular CSE7761 RX retains signed power. TX is shared by both variants;
only one RX/TX pair is allowed. Save the GPIO settings and restart the device.
The Dual R3 variant reserves the same two channels and uses project template
code 60009 for symmetrical export/import; it is not a standard Tasmota code.
Standard Tasmota RX code 7328 still imports as regular signed CSE7761 RX.
No additional persistent keys or configuration bytes are required: the mode
uses the existing GPIO channel type. Previously accumulated energy counters
are not changed.

On ESP32, use **Sonoff POW Ring (POWCT)** with `SUPLA_CSE7761` and
`SUPLA_TM1621` for the built-in LCD. The template assigns the button, LEDs,
relay, LCD and meter pins. In an existing configuration, set GPIO25 to
`CSE7761 RX - Sonoff POWCT` and leave GPIO26 as `CSE7761 TX`, then save
and restart. POWCT uses one SUPLA meter channel and the sign of the power
factor to distinguish imported from exported power. Tasmota GPIO code 7329
selects the same POWCT mode on import and export.

In **Calibrate Energy**, select the CSE7761 channel and enter the reference
power (W), current (A), or both while the measured load is stable. Calibrate
inputs A and B independently. POWCT only exposes input A. Leave a field blank
to keep its current calibration. Corrections take effect on the next reading,
apply to future energy totals and persist across restarts.

The GPIO integration supports one IC at 38400 baud, 8E1. ESP8266/ESP8285 uses
the core's EspSoftwareSerial on the configured free GPIOs, for example RX12
and TX14. RX cannot use GPIO16; the library validates the selected pins and
rejects flash-interface pins. Using GPIO1/3 disables Improv;
GPIO1 cannot be used with active serial logging. Using other free pins leaves
UART0 available for both logging and Improv without `SUPLA_DISABLE_LOGS`.
Software receive buffers are limited to 16 bytes and 96 ISR entries;
communication reliability at 38400 baud must be checked on the target device
under Wi-Fi load. The driver retains its existing timed retries and checksum
checks. No additional package or persistent configuration is introduced.

ESP32 continues to use hardware UART1 on the configured pins, independently
of the console UART used by logging and Improv. Hardware UART ownership is
checked by the shared device resource helper using GPIO function metadata.
The flag is disabled by default and hides all CSE7761 functionality when off.

Future GPIO serial functions declare a `uartOwner` and `hardwareUart` in
their `GpioFunction` metadata and acquire the resource through
`DeviceUtils::requestHardwareSerial()`. The helper rejects conflicting
configured consumers and repeated acquisition with different pins or serial
parameters. `getHardwareSerial()` remains the low-level platform setup helper;
direct callers must not bypass the checked acquisition path for shared UARTs.
The existing channel-range allocator reserves both meter numbers; initialization
also checks the range against GPIO, I2C, expanders, Zigbee and live SUPLA channels
through the shared configuration helper.

Initialization reads all eight factory coefficients and validates their
checksum and the five U/I/P coefficients before use. Invalid calibration falls
back to U=42563, IA=IB=52241 and PA=PB=44513 with a SUPLA warning.
Communication failures retry initialization; they do not count as invalid
factory calibration. Manual calibration is not required for startup.

Hardware definitions can use the same driver with any suitably configured
`Stream`, including a software UART supplied by the hardware definition:

```cpp
auto *a = new Supla::Sensor::CSE7761Meter;
auto *b = new Supla::Sensor::CSE7761Meter;
a->getChannel()->setChannelNumber(channelA);
b->getChannel()->setChannelNumber(channelB);
auto *monitor = new Supla::Sensor::CSE_7761(configuredUart, a, b);
```

The caller configures and owns the UART (38400, 8E1) and keeps it and the
meters alive. Pass `nullptr` for an unused input; separate ICs need separate
streams. `setVoltageScaling(scale)` and
`setInputScaling(input, currentScale, powerScale)` supply optional board
divider/shunt/CT scaling or measurement corrections; negative power scaling
changes that input's polarity. These settings are not persisted by the driver.
Factory conversion coefficients do not identify the external analog circuit;
hardware definitions must supply its scaling when it differs from the default
reference circuit. The GPIO UI uses scale 1 and the raw chip power polarity.

Energy is integrated from fresh active-power samples, independently of outputs.
Sampling is approximately once per second; gaps over two seconds and failed
cycles are not integrated. Counters use existing SUPLA state storage (16 bytes
per configured meter), with remote reset using the existing authorization path.
No new configuration keys or files are created. Sub-unit energy fractions are
kept in RAM and can be lost on restart; energy during outages is not recovered.
Reactive power, power factor and frequency are not currently exposed.

### Zigbee button profiles (`SUPLA_ZIGBEE`)

Use **Learn actions** to associate received events with click, double click and hold. Save the channel mappings, then use **Save learned buttons as model profile** on the device. A saved model profile records the manufacturer, model and the endpoint, command and payload of each learned action. Each mapped device keeps its own SUPLA channels.

The discovery page offers saved profiles for the current device. If there is no saved profile for the same manufacturer and model, it suggests the learned mapping from previously configured devices when their mappings agree. Open a profile to inspect its actions and compare it with received events before applying it. For supported Tuya TS0042, TS0043, TS0044 and TS0046 variants, **Configure buttons** offers the model-specific number of endpoints and the shared click, double click and hold mapping. The preset is selected by manufacturer and model. Applying the preset also saves it as a reusable model profile. An endpoint seen in a command can be configured even if its descriptor was outside the interview buffer.

Use **Transfer Zigbee profiles** to move button profiles along with other Zigbee profiles. Saving a button profile replaces the button mapping for that manufacturer and model in the shared 8 KiB Zigbee profile catalog.

If the battery percentage is missing, press a button to wake the remote. The gateway retries the ZCL battery percentage read after received commands while awaiting a valid value. Use **End pairing** to close joining while keeping the current page and device diagnostics.

### Transfer Zigbee profiles (`SUPLA_ZIGBEE`)

An IAS Zone binary profile can include `"addTamper": 1` to add a separate tamper channel when applying the profile. The profile export carries this choice. In the manual wizard, the profile preselects the option when IAS Zone Status is selected.

On the Zigbee page, open **Transfer Zigbee profiles** and select **Export all Zigbee profiles**. Save `zigbee-profiles.json`, select that file in the same section on the destination gateway, and select **Import profile**. Restart the destination to load the imported sensor profiles, then pair the devices there. The bundle includes learned button mappings, sensor profiles and socket meter settings. Existing local model configurations take priority when the destination already has a matching profile. Zigbee network credentials, device addresses, SUPLA channel numbers and local channel-to-channel actions stay on their original gateway. The bundle limit is 8 KiB of compact profile data and 32 KiB of JSON text.

The JSON format uses `version: 1` and a `profiles` array. Each entry contains `manufacturer`, `model` and `type`. A `relay` entry records `endpoint` and `energyMeter`. A `buttons` entry records endpoint rows and the cluster, command and payload of each gesture. The compact storage format on the gateway is independent of the JSON file.

The repository file `zigbee/profiles/community.json` is a profile catalog that
you can import from the Zigbee page. With `SUPLA_ZIGBEE` enabled, PlatformIO
regenerates the header in the source tree before compiling. Arduino CLI uses the
same header. To regenerate it without a PlatformIO build, run
`python scripts/embed_zigbee_profiles.py zigbee/profiles/community.json src/src/zigbee`.

### Zigbee sockets (`SUPLA_ZIGBEE`)

With `SUPLA_ZIGBEE`, choose **Relay / Socket** in Configure for a standard HA endpoint declaring On/Off (0x0006). Save creates a mapping in the existing Zigbee configuration; restart manually to activate the channel. SUPLA controls the socket. The gateway sends one initial Read Attributes for OnOff when Zigbee and the device address are available; after each successfully submitted ON/OFF command it also sends one Read Attributes on the next relay iteration, without an intentional delay. Responses and Report Attributes from the socket update the actual state. There is no periodic polling or startup switching. For Relay devices and devices declaring mains power, all mapped channels become offline when the device leaves the network or its NWK address is unavailable and return online when communication restores its network state. Battery-powered devices are excluded. Silence alone does not mark a device offline; loss of power may remain undetected until the network state changes. Offline does not change channel values. Tuya EF00 relay mappings and timed switching are not supported. Standard energy measurement is a separate optional Zigbee channel described below. Removing the mapping deactivates its transport. Socket mappings add no separate persistent keys.

### Zigbee RGB + CCT (`SUPLA_ZIGBEE`)

HA endpoints declaring On/Off (0x0006), Level Control (0x0008) and Color Control (0x0300) show **Add RGB + CCT — EPx** instead of Relay. The existing configuration wizard uses the same Save and Cancel workflow; restart after Save. A standard SUPLA RGBCCT channel uses `LightingPwmBase`, with Zigbee commands instead of GPIO/PWM. ON/OFF, brightness, RGB color and white temperature are supported. Color capabilities and physical temperature limits are read once; missing attributes use XY color and an approximate 2700–6500 K range. RGB falls back to hue/saturation when the device reports that capability without XY support. If white and RGB brightness are both nonzero, white mode takes priority because the bulb has a single color mode. There is no periodic polling and no startup ON/OFF command. The SUPLA value represents requested settings; complete feedback of the bulb's actual color/brightness is not implemented. Tuya-only lighting commands are not supported. Each configured light adds one existing 12-byte Zigbee record, with no new persistent keys or profile format. Zigbee lighting is included in `SUPLA_ZIGBEE` and does not require the local PWM feature flag `SUPLA_RGBW`.

### Raw Zigbee attribute diagnostics

With `SUPLA_ZIGBEE`, metering diagnostics are requested automatically once after each completed interview for the first described HA endpoint declaring 0x0B04 or 0x0702. Only declared metering clusters are queried. Open Network and interview (or Zigbee details for a saved channel) and use **Read metering diagnostics** to repeat the read manually. This performs a one-time read of voltage, current, power, energy, units and scaling attributes for declared 0x0B04/0x0702 clusters. Results appear in **ZCL attribute diagnostics (raw)** and Copy diagnostics, including saved channels. Only the most recently selected IEEE/endpoint and request are retained in RAM; another request replaces the results. Numeric, Boolean, enum and string attributes are supported; strings retain at most 32 raw bytes with truncation indicated. Compound types are not decoded. Values are unscaled, signed values show raw bits, and energy counters retain 48 bits. FF means no valid response captured; FE means SDK submission failed; FD means the cluster was not declared and its read was skipped; other nonzero statuses are ZCL read errors. SDK acceptance does not prove delivery. Diagnostic reads alone create no channels or persistent keys.

With `SUPLA_ZIGBEE`, **Add Relay / Socket — EPx** opens the existing configuration wizard. For an endpoint declaring 0x0B04 or 0x0702, **Additional channel (optional)** preselects the meter setting from saved relays with the same manufacturer, model and endpoint when they agree. Otherwise it defaults to **Electricity meter**. Choose **None** to add only Relay. One Save stores both mappings together, and Cancel stores neither. Restart to activate the channels. For a previously saved Relay, use **Configure Relay / Socket — EPx** in its Zigbee details to add the missing meter. Standard ZCL 0x0B04 voltage/current/active power and 0x0702 delivered energy update the SUPLA meter through the existing receiver. An initial one-time diagnostic read is followed by incoming reports, without periodic Zigbee polling; manual diagnostic reads also update the meter. Device multipliers/divisors are used when available. Missing scales use provisional V, mA, W and 0.01 kWh, requiring verification against the device; an explicitly non-kWh energy unit is not published as kWh. No energy is calculated from power. Each meter adds one existing 12-byte mapping, no separate keys or scaling configuration. Raw readings remain available in Copy diagnostics.
## Ultrasonic (HC-SR04 and JSN-SR04T)

Enable `SUPLA_ULTRASONIC` in `platformio.ini` to configure one HC-SR04 or
JSN-SR04T in TRIG/ECHO mode through **Hardware → Ultrasonic Sensor**. The feature
uses one existing SUPLA general-purpose measurement (KPOP) channel; Distance
reports centimetres and Tank Level reports percent. UART mode is not supported.

The default measurement settings are HC-SR04, Distance, minimum 2 cm, maximum
400 cm and interval 1000 ms. Assign **Ultrasonic TRIG** and **Ultrasonic ECHO**
in **GPIO Functions**, then click the assigned pin label to open the sensor
configuration and enable it. GPIO5/4 are suggested pins; select pins available
on your board. LAN pins, unavailable pins, ESP8266 flash pins and GPIO16 as ECHO
are rejected. TRIG must support output; ECHO must support interrupts.

The HC-SR04 profile accepts 2–400 cm; the JSN-SR04T profile accepts 20–600 cm.
Set the configured range for your actual sensor revision and installation.
The interval accepts 1–65535 ms, with a fixed minimum 60 ms between triggers.
Timeout (40 ms), median size (five valid samples) and trigger timing are internal
constants. Initial publication requires five valid measurements. After a missing
echo, timeout or out-of-range measurement, KPOP receives `NAN` and shows an
unavailable value; the last valid distance stays in RAM. Five new valid samples
are required before publication resumes.

Tank Level reveals a separate calibration section in the same form. Enter D0
for the empty tank and D100 for the full tank, with D0 > D100 and both points
inside the valid measurement range. The sensor calculates
`100 * (D0 - distance) / (D0 - D100)` and limits the valid result to 0–100%.
There is one Save button. Restart after saving; changing Distance/Tank Level
resets the local KPOP conversion settings so the new unit can take effect.
Previously customized SUPLA Cloud settings may require resetting to defaults
in Cloud as well.

Saving creates the versioned `us_v4` settings blob: 9 bytes for Distance or
13 bytes for Tank Level (27/31 bytes including KeyValue framing) in
`/supla-dev.cfg`. One byte stores Enabled; Disabled preserves the parameters
but prevents sensor creation after restart. Unused calibration fields are
omitted. Disabled sensors can be configured before assigning GPIOs; enabled
sensors require a valid TRIG/ECHO pair. Native KPOP also uses a 53-byte `gpm_common` blob
and a configuration-change flag. GPIO Functions is the sole source of pins and
the channel number. Restart after changing GPIO or the channel before creating
a backup. Backup includes the existing KPOP blob for the configured TRIG channel;
restore accepts its original `/supla/` path. Measurements never save configuration
to flash, and saving unchanged sensor settings performs no write.
GPIO assignments use the existing GPIO configuration and are edited only in
GPIO Functions. Previous ultrasonic configuration formats are not supported.

Both ESP8266 and ESP32 use an interrupt to timestamp ECHO edges and a
nonblocking state machine to generate TRIG and enforce timeout. The main loop
must continue running: its cadence determines the actual TRIG high duration
(at least 10 microseconds). Verify timing, Wi-Fi, GUI and OTA operation on the
physical board under load. The ECHO signal must be electrically compatible
with the ESP GPIO input voltage.

# VL53L0X (SUPLA_VL53L0X)

Enable `SUPLA_VL53L0X` in the firmware build flags (Pololu VL53L0X 1.3.1).
Configure SDA/SCL through GPIO Functions, then enable VL53L0X in **I2C Sensors**,
save, select the desired locations, save and restart. Its label links to
the separate **VL53L0X** form (`/vl53l0x`).
This form has no model selection and no second Enable control. The default I2C
address is 0x29. The **Ultrasonic** form (`/ultrasonic`) configures only HC-SR04
or JSN-SR04T. The two forms save independently; both sensors may run together.

Each sensor publishes its own KPOP channel: Distance in cm or Tank Level in %.
The common form code provides range, measurement interval, D0 (empty), D100
(full) and KPOP measurement correction. Select Distance or Tank Level and save
once. Restart to apply measurement changes. Changing function resets that
sensor's local KPOP conversion settings; Cloud formatting may also require
resetting to defaults in Cloud. Corrections use native gpm_common, not hardware
calibration. No control channel, tare or display-specific calculation is added.

VL53L0X accepts a configured range of 2-200 cm. This is not a guarantee of valid
readings for every surface. Tank calibration must satisfy
min <= D100 < D0 <= max; levels are limited to 0-100%. Invalid/status-error,
out-of-range or expired measurements are unavailable. Initialization failure
requires a restart. Validate liquid measurements with the actual tank because
reflection, foam and condensation can affect readings. Height percentage equals
volume percentage only for a constant tank cross-section.

HC/JSN retain their existing `us_v4` record, with unchanged layout. VL53L0X uses
one optional versioned key `vl_dist1`, created only when its form is saved:
7 bytes for Distance or 11 bytes for Tank Level, excluding fixed model and
Enabled (the latter already belongs to I2CSensorConfig). With 18-byte KeyValue
framing the cost is 25 or 29 bytes. Unused tank calibration fields are omitted.
Both VL53L0X sensors share the range, interval, mode and tank calibration.
The local correction field applies to the first enabled measurement channel.
Separate entries per field would cost at least 79 bytes for the same four
Distance fields; the 25-byte blob reduces this by over 25%. Both HC/JSN and
VL53L0X configured for Tank Level use two keys and 60 serialized bytes total.
The main cfg layout is unchanged. The additional cached VL53L0X settings occupy
12 bytes plus a loaded flag and compiler alignment; a second form has its own
small POST-processing state. Actual Flash/RAM growth requires a build comparison.

Both records are smaller than the LittleFsConfig separate-file threshold and
stay in `/supla-dev.cfg`, already included in export and restore. Backup also
exports each runtime sensor's native gpm_common. Allow five seconds for delayed
storage before power-off or export. OLED/TFT use existing KPOP rendering.

There is no settings migration or copying between sensors. An old shared
`us_v4` record with model 2 is not loaded by either new form, rewritten on boot
or copied to `vl_dist1`. Existing HC/JSN model 0/1 settings remain valid.
Configure VL53L0X again if needed; until its first Save it uses default Distance
settings. Existing native KPOP presentation settings are preserved and may need
resetting in Cloud when their previous unit differs. Obsolete experimental keys
are not read, written or automatically deleted. A previous custom I2C address
may require a sensor power cycle to restore 0x29.

# Configuration button gesture (SUPLA_BUTTON)

In **I/O Parameters → Buttons**, select 10 clicks (default) or a 5-second hold to enter
configuration mode, then save and restart. This applies to buttons with config
mode enabled, except OLED panel buttons. OLED panel buttons, including resistor
ladder buttons, retain their navigation gestures and enter configuration mode
only through the OLED menu. Hold OK for 1 second to open the menu. For other
buttons, the hold option also changes the normal hold timing to 5 seconds.


## BL0942

Enable `-D SUPLA_BL0942` and assign exactly one BL0942 RX/TX pair in GPIO
Functions. RX is the ESP input connected to the chip TX; TX is the ESP output
connected to the chip RX. The meter uses one SUPLA channel and reports voltage,
current, active power and imported energy integrated from positive power,
following the existing BL0939 meter pattern. Communication gaps are excluded;
the counter uses the [energy meter save policy](#energy-meter-state).

Default UART: 4800 baud, 8N1. ESP8266 uses software UART (GPIO16 cannot be RX);
ESP32 uses exclusive hardware UART1. Improv Serial is disabled when a configured
UART sensor uses its port or pins; Improv over USB CDC is unaffected. Existing
UART and ESP8266 logging conflict checks apply. No BL0942 runtime object or GPIO entry exists with the
flag disabled.

Tasmota template RX IDs are 8160..8167 on ESP32 and 7520..7527 on ESP8266;
TX uses the shared Tasmota TX ID 3200, resolved from the template RX type.
Set the RX variant in the numeric field next to **BL0942 RX** in GPIO Functions.
Import/export preserves this value in the existing ChannelConfig group:
1..4 select 4800/9600/19200/38400 baud and absolute power; 5..8 select the same
baud rates with signed power. For example, Shelly RX ID 8161 selects 9600 baud.
Only positive power contributes to imported energy.

Default references match Tasmota: voltage 15187 counts/V, current 251213
counts/A, power 596 counts/W. Adjust `SUPLA_BL0942_VOLTAGE_REFERENCE`,
`SUPLA_BL0942_CURRENT_REFERENCE` and `SUPLA_BL0942_POWER_REFERENCE` at build
time for different shunts/dividers; verify readings against a reference meter.
Protocol and scaling reference:
https://github.com/arendst/Tasmota/blob/development/tasmota/tasmota_xnrg_energy/xnrg_14_bl09xx.ino

No new persistent configuration keys or blobs are added: RX/TX use the existing
packed ChannelConfig entries (2 x 5 bytes within the existing configuration
blob, unchanged maximum blob size/RAM). The single supported meter adds 16 bytes
of persisted energy state (uint64 counter and double fraction), like BL0939.
No separate blob is needed, and unused meters create no state entries.


### Licznik impulsów

Włącz `SUPLA_IMPULSE_COUNTER` i przypisz funkcję **Licznik impulsów** w
ustawieniach GPIO. Każdy pin tworzy osobny kanał SUPLA. W Parametrach
wejść/wyjść wybierz stan aktywny LOW (zbocze opadające) lub HIGH (rosnące)
oraz podciąganie. Domyślnie licznik zlicza zbocza opadające, włącza
podciąganie na obsługiwanych pinach i używa domyślnego odstępu SUPLA 10 ms
między impulsami. GPIO16 na ESP8266 i piny ESP32 przeznaczone wyłącznie
do odczytu wymagają zewnętrznego podciągania przy styku zwieranym do masy.
Po zapisaniu uruchom urządzenie ponownie.

Typ licznika i liczbę impulsów na jednostkę ustawisz w SUPLA Cloud.
Stan licznika zapisuje biblioteka SUPLA we wspólnym cyklu zapisu urządzenia.
Import JSON dodaje liczniki w kolejności wpisów GPIO. Eksport nadaje numery
od 1 do 4 według kolejności zapisanych liczników ze zboczem opadającym.
Tasmota Counter1–4 włącza podciąganie, a Counter1n–4 je wyłącza.
Zbocze rosnące można ustawić w konfiguratorze urządzenia.

### Termopary MAX6675, MAX31855 i MAX31856

Flaga `SUPLA_THERMOCOUPLE` włącza obsługę termopar bez dodatkowych bibliotek.
W GPIO Functions przypisz `SPI SCK`, `SPI MISO` oraz osobny pin CS z funkcją
`MAX6675 CS (K)`, `MAX31855 CS` lub `MAX31856 CS (K)` dla każdego modułu.
MAX31856 wymaga również `SPI MOSI`. Moduły współdzielą linie SPI; każdy ma własny CS
oraz jeden kanał temperatury SUPLA. Po zapisaniu przypisań uruchom urządzenie ponownie.

MAX6675 i MAX31856 są skonfigurowane dla termopary K. Dla MAX31855 typ termopary
musi odpowiadać wariantowi sprzętowemu konwertera. MAX6675 nie mierzy temperatur ujemnych.
Odczyty co sekundę korzystają z harmonogramu termometru SUPLA.
Pierwszy pomiar jest dostępny po zakończeniu konwersji; przerwa termopary lub błąd
konwertera oznacza niedostępny pomiar. Przetworniki nie mają automatycznej identyfikacji:
wybierz właściwą funkcję CS. Brak urządzenia z linią MISO w stanie wysokim jest
rozpoznawany jako błąd; linia pływająca lub zwarta do masy może dawać pozorny pomiar.
Konfiguracja korzysta wyłącznie z istniejącego `ChannelConfig` i kopii zapasowej GPIO.
Import i eksport szablonów obsługuje identyfikatory Tasmoty: MAX31855 CS
`2496` (kolejne CS: `2497` itd.), CLK `2528` i DO `2560`, a także stare
identyfikatory `119`, `120`, `121` przy imporcie. Importowany CS oznacza MAX31855;
jeżeli modułem jest MAX6675, zmień funkcję tego GPIO na MAX6675 CS po imporcie.
Szablon GPIO nie przenosi ustawienia Tasmoty `SetOption94`. Eksport MAX6675
zachowuje własny identyfikator CS, aby import nie zmieniał modelu konwertera.
MAX31856 i wcześniejsze własne identyfikatory CS pozostają obsługiwane.
Nie dodaje kluczy ani bajtów do istniejącego bloba `cfg`: jeden moduł zajmuje
3 wpisy GPIO (15 bajtów), MAX31856 4 wpisy (20 bajtów), a kolejne moduły
współdzielą linie i zajmują po jednym wpisie CS (5 bajtów). Na ESP8266 limit
16 wpisów pozostaje bez zmian (80 bajtów w istniejącym blobie); nie są tworzone
osobne rekordy dla nieużywanych termopar. Obiekty termometrów powstają tylko dla
skonfigurowanych modułów. Osobny blob dublowałby przypisania GPIO.

## LM75 temperature

Enable `-D SUPLA_LM75` for LM75, LM75B or LM75C thermometers.
Assign **I2C SDA** and **I2C SCL** in **GPIO Functions**, enable **LM75**
in **I2C Sensors**, save, select the addresses, save and restart. Each sensor
creates a temperature channel with 0.5°C resolution over -55°C to 125°C.

Supported addresses are **0x48-0x4F**, selected by pins A2/A1/A0.
ACK confirms only an occupied address: there is no common model-ID check,
so ensure the responding device is an LM75. The driver reads the temperature
register directly without additional libraries or waiting for conversions.
The sensor must operate in continuous mode (the power-on default); the driver
does not change shutdown or thermostat settings and does not use the OS output.

Read errors or out-of-range values publish temperature unavailable. The next
scheduled read retries on the same bus and address. Disabling `SUPLA_LM75`
removes its descriptor, UI option and runtime driver.

Protocol reference: [Texas Instruments LM75B/LM75C datasheet](https://www.ti.com/lit/ds/symlink/lm75b.pdf).

## Roller shutter physical buttons

An expander roller shutter uses one SUPLA channel. Initial OUT labels number
configured outputs in SUPLA channel order, with roller shutter UP before DOWN.
Each roller shutter direction has its own OUT number; relays
use the same numbering. Adding or removing outputs can change these numbers.
Saving expander changes still requires a free pair of channel numbers.
Initial labels do not overwrite names already set in SUPLA Cloud.

With `SUPLA_ROLLERSHUTTER`, assign UP and DOWN buttons through the existing
GPIO or expander configuration and control group. Buttons use the SUPLA
library's `attach()` bindings, without a separate project-specific button mode.
For monostable buttons, a short click starts movement or stops ongoing movement.
Holding the button still permits manual movement; releasing it stops that movement.
Local, expander and mixed connections use the same bindings. No additional
configuration keys are created for the button mode.
