# Persistent SUPLA settings inventory

Backup policy updated by [architecture revision 2](backup-restore-design.md):
export only EEPROM user configuration (A) and calibration (C), through typed
records. Runtime (B), Stage2 (D), raw EEPROM and preambles are excluded. Storage
locations below describe the current code, not the proposed migrated layout.

Source audit of the current GUI-Generic-NX application and the SUPLA storage,
protocol and component implementations it uses. This is a source inventory, not
a dump of a connected device. Optional rows exist only when the corresponding
feature is built, instantiated and configured. Unused library examples and other
storage backends are not evidence that this application stores their settings.

**Preserve GUID and AuthKey together. Both are 16-byte LittleFS blobs. Neither
belongs to the application's EEPROM state stream.** If either key cannot be
loaded, startup generates and saves a new pair. New random values cannot recreate
the old cloud identity. The runtime registration flag is not persistent.

Table notation:

- **KV**: LittleFS `/supla-dev.cfg`, with `/supla-dev.cfg.bak` as fallback.
- **B(key)**: a blob in KV when its payload is less than 32 bytes, otherwise
  LittleFS `/supla/<key>`. Reads also support existing inline blobs.
- **E**: the SUPLA element-state stream in emulated EEPROM, starting at logical
  offset 0 including its preambles. Individual element offsets are not fixed.
- **n**: SUPLA channel number; **id**: the identifier explicitly stated in a row.
- **Conditional**: required when that protocol, interface or feature is used.
- **Local = Yes/Conditional**: needed to preserve configured local behavior,
  not necessarily needed merely to boot.
- **Regenerate = No**: defaults or newly generated values cannot reproduce the
  configured value. A default that permits boot is not an equivalent restore.
- **Backup = Yes**: include when present; do not create absent/default records.

## Identity, registration and SUPLA connection

| Setting | Storage location | Data type | Purpose | Required for device identity | Required for cloud reconnection | Required for local operation | Should be included in backup | Can be regenerated safely |
|---|---|---|---|---|---|---|---|---|
| GUID | KV `guid` | 16-byte binary blob | Stable SUPLA identity; also input to MQTT client ID | Yes | Yes | Conditional: MQTT identity; startup also checks it | Yes, exact bytes | No; random replacement is a different identity |
| AuthKey | KV `authkey` | 16-byte binary blob | Device authentication secret | Yes, credential paired with GUID | Yes | Not intrinsic to offline controls; startup checks it | Yes, exact bytes | No |
| Account email | KV `email` | NUL-terminated string, `SUPLA_EMAIL_MAXSIZE` bound | Account association and registration | Account binding, not GUID itself | Yes for SUPLA | No | Yes | No |
| SUPLA server | KV `suplaserver` | String, `SUPLA_SERVER_NAME_MAXSIZE` bound | Connection endpoint | No | Yes, or successful autodiscovery | No | Yes | Conditional: autodiscovery exists; preserve custom endpoints |
| SUPLA port | KV `suplaport` | `int32_t` | Endpoint port; affects TLS selection | No | Conditional: nondefault port | No | Yes | Default only; not arbitrary custom port |
| SUPLA protocol enable | KV `suplacommproto` | `int8_t` | Enable/disable SUPLA transport; absent defaults enabled | No | Yes when SUPLA is intended | Conditional: intended offline/MQTT-only mode | Yes | Default only |
| SUPLA TLS verification policy | KV `security_level` | `uint8_t`: 0 built-in CA, 1 custom CA, 2 skip verification | Select trust policy when SUPLA TLS is used | No | Conditional: TLS | No | Yes | No for a custom policy |
| Custom SUPLA CA | LittleFS `/custom_ca.pem` | PEM text file | Trust anchor for custom-server TLS | No | Conditional: custom CA selected | No | Yes | No; must retain or obtain the same trusted CA |
| Default public/private SUPLA CAs | Firmware, `suplaCACert` / `supla3rdPartyCACert` | Certificate text | Default TLS trust anchors | No | Conditional: TLS | No | No user payload; record firmware version | Supplied by compatible firmware |
| Device display name | KV `devicename` | String, `SUPLA_DEVICE_NAME_MAXSIZE` bound | User label, registration metadata and naming | No; not the GUID | Not an authentication credential | Conditional: names shown locally | Yes | Default only; custom name is lost |
| Device operating mode | KV `devicemode` | `int32_t` enum | Normal/config/test/update startup mode | No | Conditional: config/update mode changes connection behavior | Yes | Yes, but validate/normalize transitional modes on restore | Default normal mode is possible, not the original choice |
| Device configuration pending-sync marker | KV `devcfg_chng` | `uint8_t` | Remember locally changed device settings awaiting server sync | No | Not for authentication; required for pending sync semantics | Conditional | Yes, interpret during migration | Not blindly; clearing may lose pending changes |
| Channel configuration pending-sync marker | KV `<n>_cfg_chng` | `uint8_t` | Same, per channel/default config type | No | Not for authentication; required for pending sync semantics | Conditional | Yes, with channel mapping | Not blindly |
| Registration status | RAM `SuplaSrpc::registered` | Integer state machine | Current connection/registration progress | No persistent setting | Re-established by protocol | No | No | Yes, by reconnecting |
| Server-side device record and channel IDs | SUPLA server, not local backup storage | Server database records | Account ownership, cloud channel identity and history | Server side | Server must recognize restored credentials | No | Not available in a device backup | Not recreated by a local backup; preserve GUID and channel numbering |
| Legacy LocationID / LocationPWD | Protocol definitions only; no persistent application key or current registration path found | Legacy integer + password array | Older location-based registration | Not used by this application | No for its email/AuthKey path | No | No invented fields | Not applicable |
| ManufacturerID / ProductID / firmware version | Runtime registration header populated by firmware | `int16_t` IDs and version string | Product/capability metadata | Product description, not unique credential | Firmware must advertise compatible capabilities | Conditional | Metadata only, not restored as arbitrary configuration | From matching firmware |
| Hardware MAC/chip identity | Hardware/platform, not SUPLA KV identity | Hardware-specific identifier | Network identity and hardware identification | Hardware identity only; distinct from GUID | Network-dependent | Conditional: networking | Metadata only; do not overwrite on replacement | Use target hardware's own identifier |

Evidence: [config.cpp](../lib/supla-device/src/supla/storage/config.cpp),
[key_value.cpp](../lib/supla-device/src/supla/storage/key_value.cpp),
[SuplaDevice.cpp](../lib/supla-device/src/SuplaDevice.cpp) (`loadConfig`,
`factoryReset`), [supla_srpc.cpp](../lib/supla-device/src/supla/protocol/supla_srpc.cpp)
(`onLoadConfig`, registration result handling, autodiscovery),
[register_device.cpp](../lib/supla-device/src/supla/device/register_device.cpp),
[proto.h](../lib/supla-device/src/supla-common/proto.h).

The factory-reset path explicitly restores GUID and AuthKey after clearing
configuration. A backup/restore intended to replace the same logical device must
retain that pair too. The code's missing-key path regenerates **both**, not just
the missing key. Do not run the original and replacement simultaneously with
the same restored identity.

## Network, MQTT and local access

| Setting | Storage location | Data type | Purpose | Required for device identity | Required for cloud reconnection | Required for local operation | Should be included in backup | Can be regenerated safely |
|---|---|---|---|---|---|---|---|---|
| Primary WiFi SSID | KV `wifissid` | String, max 32 characters + terminator | Join selected network | No | Conditional: WiFi | Conditional: LAN/WebUI access | Yes | No |
| Primary WiFi password | KV `wifipasswd` | String, API buffer bound 64 bytes | WiFi authentication | No | Conditional: protected WiFi | Conditional: LAN/WebUI access | Yes, secret | No |
| Alternative WiFi SSID/password | KV `altwifissid`, `altwifipasswd` | Same string types | Alternative network credentials supported by Config API | No | Conditional: alternate network | Conditional | Yes if present | No |
| WiFi/Ethernet disable flags | KV `wifi_dis`, `eth_dis` | `uint8_t` | Interface selection | No | Conditional | Conditional | Yes | Default only |
| WiFi IP configuration | B(`wifi_cfg`), currently KV | Packed 24-byte `NetifConfigBlob` | Version, DHCP/static mode, IPv4, mask, gateway, DNS1/2 | No | Conditional: network routing/DNS | Conditional: local networking | Yes | DHCP lease can; static settings cannot |
| Ethernet IP configuration | B(`eth_cfg`), currently KV | Same packed 24-byte blob | Ethernet addressing/routing/DNS | No | Conditional: Ethernet | Conditional | Yes | DHCP lease can; static settings cannot |
| MQTT protocol enable | KV `mqttcommproto` | `int8_t` | Enable MQTT, absent defaults disabled | No | No for SUPLA; yes for intended MQTT | Conditional: local MQTT | Yes | Default only |
| MQTT server / port | KV `mqttserver`, `mqttport` | String / `int32_t` | Broker endpoint | No | Conditional: MQTT broker | Conditional: local broker | Yes | No for custom endpoint |
| MQTT authentication enable | KV `mqttauth` | `int8_t` | Select broker credential use | No | Conditional: MQTT | Conditional | Yes | Default only |
| MQTT username / password | KV `mqttuser`, `mqttpasswd` | Strings, API bounds 256 bytes each | Broker credentials | MQTT account binding | Conditional: authenticated MQTT | Conditional | Yes, secrets | No |
| MQTT TLS enable / broker verification | KV `mqtttls`, `mqttverify` | `int8_t` each | Broker encryption and CA verification policy | No | Conditional: MQTT | Conditional | Yes, preserve absence as well as explicit values | No; absent verification policy has legacy-dependent behavior |
| MQTT custom CA | LittleFS `/mqtt_ca.pem` | PEM text | Broker trust anchor | No | Conditional: custom broker TLS | Conditional | Yes | No |
| MQTT QoS / retain | KV `mqttqos`, `mqttretain` | `int32_t` / `int8_t` | Delivery/persistence semantics | No | Not required for authentication | Conditional: MQTT behavior | Yes | Default only |
| MQTT topic prefix | KV `mqttprefix` | String, read buffer 49 bytes | Topic namespace | Conditional: integration identity | Not SUPLA authentication | Conditional: MQTT consumers | Yes | No for custom namespace |
| MQTT client ID | Derived in RAM by `generateClientId()` | `SUPLA-` + hex of first 8 GUID bytes | Broker connection identity | Derived from GUID | Conditional: MQTT | Conditional | No separate field; retain GUID | Yes, from the same GUID |
| WebUI credentials | KV `auth_user`, `auth_pass` | Strings; runtime buffers 32/64 bytes | Local HTTP authentication | No | No | Yes for preserved access control | Yes, secrets | Default credentials are not equivalent |
| Local WebUI enable | KV `local_web_server` | `uint8_t` | Start local WebUI outside configuration mode | No | No | Conditional: WebUI | Yes | Default only |
| SUPLA configuration-mode password | B(`cfgpass`) = `/supla/cfgpass` | Packed 48-byte salt + SHA password structure | Library configuration-mode access protection; distinct from HTTP credentials | No | No | Conditional: this protection is configured | Yes if present | No without the original password; preserve salted hash |
| TLS sessions, live sockets, DHCP lease | Runtime/platform-managed, no Config key | Runtime state | Current transport session | No | Re-established | Conditional | No | Yes through network/TLS negotiation |
| Client private key/client certificate | No such persisted credential in the active LittleFsConfig/SRPC path | Not applicable | SUPLA uses AuthKey plus server TLS validation here | No separate setting | No separate setting | No | No invented field | Not applicable |

Evidence: [config.cpp](../lib/supla-device/src/supla/storage/config.cpp),
[config.h](../lib/supla-device/src/supla/storage/config.h),
[netif_config.h](../lib/supla-device/src/supla/network/netif_config.h),
[network.cpp](../lib/supla-device/src/supla/network/network.cpp),
[mqtt.cpp](../lib/supla-device/src/supla/protocol/mqtt.cpp),
[esp_web_server_auth.cpp](../src/src/network/esp_web_server_auth.cpp),
[local_web_server_parameter.h](../src/src/html/local_web_server_parameter.h).
The active LittleFS backend overrides the generic `custom_ca`/`mqtt_ca` string
storage APIs with the PEM files above; those generic names are not extra active
certificate stores. `Config::getAESKey()` returns false and this application
instantiates `LittleFsConfig`, not an encrypted/device-data configuration backend.

## Channel, sensor and application configuration

| Setting | Storage location | Data type | Purpose | Required for device identity | Required for cloud reconnection | Required for local operation | Should be included in backup | Can be regenerated safely |
|---|---|---|---|---|---|---|---|---|
| GPIO assignments, channel types/groups/numbers, I2C sensor definitions | B(`cfg`) = `/supla/cfg` | Packed `ConfigData` containing `ChannelConfig` and `I2CSensorConfig` arrays/counts | Recreate application hardware and channel topology | Yes for channel identity, not GUID | Yes for matching original channel layout | Yes | Yes, with board/schema validation | No; default template is not an equivalent configuration |
| Applied template information | `cfg` plus `devicename`; compiled `TEMPLATE_JSON` when supplied | Resulting channel configuration + string | Template import applies configuration and name | Channel topology | Conditional | Yes for applied configuration | Include resulting settings; template metadata only if available | Export can reconstruct a template projection, not all settings or original template provenance |
| SUPLA channel function | KV `<n>_fnc` | `int32_t` | Effective channel role/function | Channel semantics | Conditional: original channel behavior | Yes for affected controls | Yes | Not safely assumed from defaults/server |
| Button dedicated function | KV `btnFunc<gpio>` | `int32_t` enum | HVAC/shutter/panel/legacy action selection | No | No | Yes | Yes; GPIO migration must rename keys | No |
| Resistor-ladder inputs/buttons | B(`ladderConfig`) | Versioned variable-length binary blob | Configured GPIOs, counts, ADC targets/tolerances, type/function/group | No | Conditional: resulting channels | Yes | Yes | No |
| Button electrical type | KV `<id>_btn_type` | `int32_t` enum | Input type, polarity/pull-up behavior; ID is button config identity | No | No | Yes | Yes | No |
| Button hold/multiclick timing | KV `btn_hold`, `btn_multiclick` | `uint32_t` milliseconds | Input gesture thresholds | No | No | Yes | Yes | Default only |
| Configuration-button enable | KV `<id>_btn_cfg`, legacy fallback `btn_cfg` | `int32_t` | Button enters configuration mode; library setting | No | No | Conditional: config access | Yes if present | Default only |
| Action-trigger publish/local handling | KV `<n>_mqtt_at` | `int32_t` enum | Server-driven or publish-all action behavior | No | No for authentication | Yes for button/local-action behavior | Yes | Default only |
| RGBW button behavior | KV `<n>_rgbw_btn`, legacy fallback `rgbw_btn` | `int32_t` enum | Lighting button control mode | No | No | Yes | Yes | Default only |
| PWM frequency | KV `pwm_freq` | `uint32_t` | Lighting PWM frequency | No | No | Conditional: lighting/hardware | Yes | Default only |
| Lighting legacy migration marker | KV `<n>_lgc_mig` | `uint8_t` | Select correct old/new lighting state interpretation | No | No | Yes when restoring related state | Retain in complete LittleFS snapshot; never use to re-import B runtime | No; dropping may reinterpret EEPROM bytes |
| Relay overcurrent threshold | KV `<n>_oc_thr` | `uint32_t` | Relay overcurrent protection | No | No | Conditional: supported relay protection | Yes | No |
| Temperature/humidity corrections | KV `corr_<n>_0`, `corr_<n>_1` | `int32_t` | Sensor correction, validated to -500..500 | No | No | Yes for calibrated readings | Yes | No |
| DS sensor bindings | B(`<id>_ds_sensor`) | `DsSensorConfig` blob | Sensor ROM address and channel binding; ID is persisted SubDeviceId | Yes for sensor/channel association | Yes for preserving discovered sensor channels | Yes | Yes | Rediscovery is possible but does not guarantee identical channel binding |
| Meter current-transformer type | KV `<n>_em_ct` | `int32_t` | Meter CT configuration | No | No | Conditional: supported meter | Yes | No |
| Meter phase LED mode | KV `<n>_em_led` | `int8_t` | Meter indicator policy | No | No | Conditional | Yes | Default only |
| Meter voltage/power LED thresholds | KV `<n>_em_led_vl`, `<n>_em_led_vh`, `<n>_em_led_pl`, `<n>_em_led_ph` | `int32_t` each | Low/high thresholds for phase indication | No | No | Conditional | Yes | Default only |
| Roller-shutter configuration | B(`<n>_rs_cfg`) | Roller-shutter configuration struct | Motor/button orientation, margins and configured behavior | No | No | Yes | Yes | No; not a substitute for EEPROM travel calibration |
| Shutter/blind tilt configuration | B(`<n>_tilt_cfg`) | Tilt configuration struct | Supported blind timing, angles and tilt behavior | No | No | Conditional: tilt-capable channel | Yes if present | No |
| HVAC configuration | B(`<n>_hvac_cfg`) | `THVACConfig`-related binary payload | Thermostat algorithm, limits, sensor/control configuration | Channel semantics | No for authentication | Yes | Yes | No |
| HVAC weekly schedules | B(`<n>_hvac_weekly`), B(`<n>_hvac_aweekly`) | Weekly schedule structures | Primary/alternative HVAC schedules | No | No | Yes | Yes | No |
| HVAC schedule pending-sync flag | KV `<n>_weekly_chng` | `uint8_t` | Preserve unsent schedule changes | No | Pending-sync semantics | Conditional | Yes with schedule | Not blindly |
| Binary sensor server inversion | KV `<n>_srv_invrt` | `uint8_t` | Effective server-requested input polarity | No | No | Yes for reported/control semantics | Yes | No |
| Binary sensor configuration | B(`<n>_bs_cfg`) | Binary sensor configuration struct | Function-specific binary input configuration | No | No | Conditional | Yes | No |
| OLED settings | `/supla/oledConfig` | Packed 262-byte `OledConfigBlob` | Display type, brightness, timeout, screen time and labels | No | No | Conditional: OLED UI | Yes | Default only |
| Direct Links | `/supla/dl<slot>_v1` | `Settings`: URL[256], interval `uint16_t`, type/enabled `uint8_t` | Remote SUPLA direct-link sensor source and polling | No | Conditional: direct-link source credentials in URL | Conditional | Yes, URLs may contain secrets | No |
| Status LED mode | KV `statusled` | `int8_t` | Connectivity/status indication | No | No | Conditional: indicators | Yes | Default only |

Evidence: [application storage.cpp](../src/src/device/storage.cpp),
[device_config.h](../src/src/device/device_config.h),
[template_board.cpp](../src/src/template/template_board.cpp),
[channel_manager.cpp](../src/src/device/channel_manager.cpp),
[button.cpp](../lib/supla-device/src/supla/control/button.cpp),
[action_trigger.cpp](../lib/supla-device/src/supla/control/action_trigger.cpp),
[lighting_pwm_base.cpp](../lib/supla-device/src/supla/control/lighting_pwm_base.cpp),
[relay.cpp](../lib/supla-device/src/supla/control/relay.cpp),
[therm_hygro_meter.cpp](../lib/supla-device/src/supla/sensor/therm_hygro_meter.cpp),
[multi_ds_handler_base.cpp](../lib/supla-device/src/supla/sensor/multi_ds_handler_base.cpp),
[electricity_meter.cpp](../lib/supla-device/src/supla/sensor/electricity_meter.cpp),
[roller_shutter_interface.cpp](../lib/supla-device/src/supla/control/roller_shutter_interface.cpp),
[hvac_base.cpp](../lib/supla-device/src/supla/control/hvac_base.cpp),
[binary_base.cpp](../lib/supla-device/src/supla/sensor/binary_base.cpp),
[oled.h](../src/src/display/oled.h), [direct_links.cpp](../src/src/sensor/direct_links.cpp).

## Device-level library settings and update policy

These have persistence handlers in the linked SUPLA components, but support bits
and actual application capabilities determine whether they are used. A tag's
presence in `config_tags.h` alone does not prove that a device creates it.

| Setting | Storage location | Data type | Purpose | Required for device identity | Required for cloud reconnection | Required for local operation | Should be included in backup | Can be regenerated safely |
|---|---|---|---|---|---|---|---|---|
| Power LED policy | KV `pwr_led` | `int8_t` | Supported power indicator behavior | No | No | Conditional | Yes if present | Default only |
| Screen brightness and automatic adjustment | KV `bright`, `adj_auto_br` | `int32_t` each | Remote device UI settings | No | No | Conditional | Yes if present | Default only |
| Home screen content | KV `home_screen` | `int8_t` | Screen content selection | No | No | Conditional | Yes if present | Default only |
| Screen delay and delay type | KV `scr_delay`, `scr_delay_t` | `int32_t` each | Screen timeout behavior | No | No | Conditional | Yes if present | Default only |
| UI disable and temperature limits | KV `disable_ui`, `min_temp_ui`, `max_temp_ui` | `uint8_t`, `int32_t`, `int32_t` | Restrict supported local controls | No | No | Conditional | Yes if present | No for intended restrictions |
| Volume | KV `volume` | `uint8_t` | Supported device sound level | No | No | Conditional | Yes if present | Default only |
| Automatic time synchronization | KV `timesync_auto` | `uint8_t` | Clock synchronization policy | No | Not authentication | Conditional: clock/schedules | Yes if present | Default only |
| Modbus configuration | B(`modbus_cfg`) | `TDeviceConfig_Modbus` payload | Supported Modbus device settings | No | No | Conditional: capability not established for this application | Yes if present | No |
| Thermal protection | B(`thermal_cfg`) | Thermal-protection configuration blob | Supported device thermal safety policy | No | No | Conditional: capability | Yes if present; validate target hardware | No |
| Input activation | B(`input_act`) | Input-activation configuration blob | Supported device input policy | No | No | Conditional: capability | Yes if present | No |
| Firmware update server | KV `swupdateurl` | String | Library OTA endpoint | No | No for normal SUPLA connection | Conditional: updates | Yes if present | Default only |
| OTA certificate bypass / beta selection | KV `swUpdNoCert`, `swupdatebeta` | `int8_t` each | Library update trust/channel policy | No | No | Conditional: updates | Yes if present | Default only |
| Automatic update policy | KV `ota_mode` | `uint8_t` enum | Forced off/disabled/security/all updates | No | No | Conditional: updates | Yes if present | Default only |

Evidence: [remote_device_config.cpp](../lib/supla-device/src/supla/device/remote_device_config.cpp),
[status_led.cpp](../lib/supla-device/src/supla/device/status_led.cpp),
[clock.cpp](../lib/supla-device/src/supla/clock/clock.cpp),
[config.cpp](../lib/supla-device/src/supla/storage/config.cpp).
Other tags for unrelated library components, such as container/valve settings,
are not instantiated by the application's inspected channel factory. Preserve
unknown existing records in an exact backup rather than treating a static
allowlist as a complete future schema.

## EEPROM state and recovery records

| Setting | Storage location | Data type | Purpose | Required for device identity | Required for cloud reconnection | Required for local operation | Should be included in backup | Can be regenerated safely |
|---|---|---|---|---|---|---|---|---|
| SUPLA storage preambles | E offset 0: 8-byte `Preamble`; normal first section preamble at offset 8: 7-byte `SectionPreamble` | Packed tag/version/count and type/size/two CRC16 values | Describe and validate state stream | No | No | Needed to decode restored raw state | No; generate framing from validated typed records | Yes only from validated compatible payload/layout |
| Relay state and duration | E, each relay's serialization position | `uint32_t` duration + `uint8_t` flags | ON/OFF and timer/impulse persistence | No | No | Yes for state continuity | A: configured interval only; exclude B: ON/OFF and remaining countdown | No for prior state; safe defaults lose continuity |
| Action-trigger server action mask | E when action-trigger storage is enabled | `uint32_t` bitmask | Remember server-selected actions, including local-action disabling | No | No for login | Yes for offline action behavior | Yes as A: configured action policy, with channel validation | Server may resend; offline recovery cannot assume it |
| Lighting state | E, lighting element position | Byte-valued RGB/brightness fields, previous nonzero brightness; CCT also temperature field | Restore RGB/RGBW/dimmer/CCT state | No | No | Yes for continuity | No: B runtime state | No |
| Shutter travel calibration and position | E, shutter element position | `RollerShutterStateData`, or tilt variant | Opening/closing times, last position, optional tilt position | No | No | Yes; contains calibration, not just transient motion state | C: travel times only; exclude B: position/tilt position | No without recalibration/referencing |
| HVAC operating state | E, HVAC element position | `THVACValue`, working/manual modes, countdown end, manual heat/cool setpoints | Restore mode/setpoints and timed operation | No | No | Yes | A: intentional manual preferences only; exclude B: active state/deadlines | No |
| HLW8012 accumulated energy | E, HLW element position | Unsigned 64-bit counter | Preserve meter total | No | No for login; relevant to meter continuity | Yes | No: B counter, not calibration | No |
| HLW8012 calibration | E immediately after its energy counter | Three serialized `double` multipliers + `bool currentWhen` | Current/voltage/power calibration and selector polarity | No | No | Yes | Yes as C, typed fields with target hardware validation | No |
| CSE7766 accumulated energy and calibration | E, CSE element position | Energy counter + three `double` multipliers | Meter continuity and current/voltage/power calibration | No | No for login | Yes | C: three multipliers only; exclude B: energy counter | No |
| PZEM energy reading | External meter, read through `pzem.energy()`; no application EEPROM total serializer found in PZEM adapter | Meter-provided numeric value | External meter's accumulated energy | No | No | Conditional | Report as external state; a device LittleFS/EEPROM backup does not capture the meter's NVM | Not from this device's files; replacing meter loses its own state |
| Stage2 recovery contract | ESP8266 EEPROM logical offset 512, 289 bytes through offset 800 | Packed `OtaStage2Settings`, CRC32 | Magic/size/flags, SSID/password, options hash, builder URL, board/profile IDs, activity LED GPIO | No SUPLA GUID/AuthKey here | WiFi only for rescue; not SUPLA registration | No for normal operation | No: D; never export or restore its bytes | Recreate for the next rescue from target settings |

Evidence: [main.cpp](../src/main.cpp),
[eeprom.cpp](../lib/supla-device/src/supla/storage/eeprom.cpp),
[storage.h](../lib/supla-device/src/supla/storage/storage.h),
[storage.cpp](../lib/supla-device/src/supla/storage/storage.cpp),
[simple_state.cpp](../lib/supla-device/src/supla/storage/simple_state.cpp),
the component `onSaveState`/`onLoadState` methods linked above,
[HLW_8012.cpp](../src/src/sensor/HLW_8012.cpp),
[CSE_7766.cpp](../src/src/sensor/CSE_7766.cpp),
[PzemV3.h](../lib/supla-device/src/supla/sensor/PzemV3.h),
[HTTPUpdateServer.cpp](../src/src/update/HTTPUpdateServer.cpp),
[ota_contract.h](../update/stage2/src/ota_contract.h).

`Eeprom::init()` calls `EEPROM.begin(1024)` on ESP8266 and `EEPROM.begin(512)`
on ESP32 when no size override is supplied. `main.cpp` supplies only starting
offset 0. These are logical emulation sizes, not a portable physical flash image.
The ESP32 platform's underlying EEPROM emulation storage is outside this
application implementation; do not assume the ESP8266 flash addresses apply.

The application does not call `enableChannelNumbers()`, whose default is false.
State is consequently serialized in element iteration order. Matching total
size and CRC alone does not prove matching element meanings. Channel/component
order and per-component serialization layouts must match or be migrated.

**Do not blindly restore all 1024 EEPROM bytes on ESP8266.** The Stage2 contract
occupies 512..800. The inspected application does not register a separate SUPLA
section reserving that range or prove that every possible channel-state stream
ends below 512. A known legacy decoder must reject overlap before extracting
A/C fields; raw state snapshot/import is prohibited. Revision 2 protects the
whole Stage2 erase unit and eliminates restore EEPROM commits. This is a source-level risk, not a demonstrated device
corruption event.

## LittleFS backup boundary and audit limits

The concrete user-data backup boundary is the decoded KV database, all existing
`/supla/*` blobs and the two custom CA files, plus only typed EEPROM A/C
records migrated into the LittleFS store. Runtime and Stage2 data are excluded. `/supla-dev.cfg.bak` is an internal fallback copy, not a separate user
setting: an exact filesystem snapshot can retain both; a semantic restore should
write a consistent validated primary/fallback pair. Unknown existing user files
and records must be retained for exact restore and explicitly assessed before
hardware migration.

The active backend is [littlefs_config.cpp](../lib/supla-device/src/supla/storage/littlefs_config.cpp).
Its default KV serialization buffer is 1024 bytes. Large blobs are separate files;
the 1024-byte limit is not the total configuration size. Reading only
`/supla-dev.cfg`, EEPROM, or the exported GPIO template independently cannot
produce a complete backup.

No device dump, build or runtime test was performed. Actual persisted values,
optional records, SDK-owned storage and external meter NVM cannot be established
from source alone. The external Stage2 updater source remains unavailable, which
limits verification of rescue preservation but does not block this inventory.

