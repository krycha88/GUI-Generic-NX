# Persistence audit — SuplaDeviceGUI

Date: 2026-09-15. Goal: assess reducing `Supla::LittleFsConfig configSupla(2048)` to 1024 without losing configuration. No firmware changes, builds, uploads, or configuration deletions were performed.

## Decision

Prioritize consolidating the OLED configuration into one versioned blob >=32 bytes, then consolidating per-GPIO button functions. These save **256–504 bytes + 22 bytes per configured button** from the main serialized configuration. For three buttons: **322–570 bytes**. A 1024-byte limit is plausible but NOT proven without the actual device key ledger and a fully configured worst-case profile. Do not simply lower the constructor yet.

Important correction to earlier advice: `setBlob()` is NOT always separate-file storage in this checkout. Only payloads **>=32 bytes** use a separate file. Shortening keys saves **zero** bytes because keys have a fixed-width serialized field.

## Evidence, coverage, and limits

- `calls.csv`: source locations, nearest enclosing function (heuristic), read/write/erase operation, literal/symbolic/dynamic key, ownership tier and size rule. Includes Config wrapper consumers where resolvable.
- `items.csv`: grouped item expressions with readers, writers, erasers, storage and size estimates. Dynamic keys and generic parameter tags explicitly remain unresolved where static association is ambiguous; they are not assumed absent.
- `tags.csv`: tag definitions and all source references, including generic HTML parameter constructors and remote-device configuration consumers.
- `structures.md`: individual fields of the main persistent structures, including all HVAC configuration and schedule fields. Their storage/ownership/removal policy is the parent structure's policy below.
- `scan-summary.json`: exact search counts and exclusions.
- `inventory.py`: reproducible static scanner and optional offline size-only decoder of a copied `/supla-dev.cfg`. Decoder does not print credential values.

Search spans application, framework, other libraries, examples and tests in repository-visible C/C++/Arduino files. Generated build output, Git internals and managed components are excluded. Examples/tests and unused backends are indexed but NOT counted as live firmware settings. This is a static audit, not a linker/call-graph proof: feature flags, instantiated elements, submitted forms, runtime-created channel numbers, prior firmware and existing flash contents determine the actual key set. A CSV reference is not proof that its code runs on this device. Exact per-device total, orphan list and heap usage remain unverified.

There is no exact `ConfigParameter` class in the searched sources. The relevant mechanisms are `CustomCheckboxParameter`, `CustomTextParameter`, `SelectInputParameter`, specialized `*Parameters` elements, and their `Storage::ConfigInstance()` accesses. They do not constitute another independent database.

## Physical stores and exact byte accounting

| Store | Contents | Counts against 1024? | Evidence |
|---|---|---|---|
| `/supla-dev.cfg` and `.bak` | Same serialized KeyValue list | Yes, one list; backup does not double RAM buffer | `littlefs_config.cpp:108` |
| `/supla/<key>` | Blob payload >=32 bytes | No; separate direct file writes | `littlefs_config.cpp:349` |
| Short blobs <32 bytes | Inline KeyValue payload | Yes | Same routing function |
| `/custom_ca.pem`, `/mqtt_ca.pem` | Certificates via LittleFsConfig overrides | No; certificate rendering/TLS may still allocate RAM | `littlefs_config.cpp:18` and CA methods |
| `Supla::Eeprom` state storage | Element state, counters, HVAC runtime state | No | `src/main.cpp`, Storage::ReadState/WriteState |
| RAM ConfigData/channel-manager maps/OLED FSM | Working data | Only explicitly serialized fields count | `device_config.h`, `channel_manager*`, `oled.h` |
| Other library backends/examples | SPIFFS, Linux, FRAM, etc. | Not this instantiated backend | See indexed source tier |

`KeyValueElement::serialize()` (`key_value.cpp:531`) stores 15 key bytes + 1 type byte + 2 size bytes = **18 bytes overhead**:

- int8/uint8: **19 bytes**.
- int32/uint32: **22 bytes**.
- string with L UTF-8 bytes, excluding NUL: **19 + L bytes**, including empty strings (19).
- inline blob B: **18 + B bytes** if B<32.
- separate blob B>=32: **0 main-config bytes**, B file payload bytes, plus filesystem overhead.

No extra main-file header is added by `serializeToMemory()`. Costs are serialized costs, not total heap costs. `KeyValueElement` also allocates a linked-list node (approximately 28–32 bytes on a 32-bit ABI, depending on enum size/alignment), allocator metadata, and string/blob payload. Do not use 19/22 as the heap allocation estimate.

The 2048-byte temporary buffer is allocated during load/commit and freed afterwards. Reducing it saves **1024 bytes of peak temporary heap**, not 1024 permanently reserved bytes. Consolidating entries can additionally reduce persistent KeyValue node allocations.

## Application-owned items: full active schema

All rows name distinct keys or explicitly indexed families. B = actual blob length, L = stored string byte length. Savings assume the item is present.

| Item / fields | Storage and cost | Why / reader | Writer | Removal / optimization decision |
|---|---|---|---|---|
| `oled_cfg_version` | main int32, 22 | OLED scalar-format migration detection; OledParameter::onLoadState | OledParameter::onSaveState | Move version into new OLED blob; do not delete before successful migration |
| `oled_type` | main uint8, 19 | Display geometry/model; onLoadState then SuplaOled::onInit | onSaveState, handleResponse changes RAM | Persist; move into blob |
| `oled_backlight` | main int32, 22 | Backlight timeout; onLoadState/iterateAlways | onSaveState | Persist; uint16 in blob, no native Config uint16 API |
| `oled_screen_time` | main int32, 22 | Automatic screen interval; onLoadState/iterateAlways | onSaveState | Persist; uint16 in blob |
| `oled_brightness` | main uint8, 19 | Display brightness; onLoadState/initializeDisplay | onSaveState | Persist; move into blob |
| `oled_text_0` ... `oled_text_7` (each) | main string, 19+L each, L<=31 in current fixed buffer | Boot-time frame names plus pending names shown in form; onLoadState and send | handleResponse; old-blob migration writes all eight, even empty | Persist user names; omit empty keys only if both form fallback and boot semantics are changed; preferably move all to blob |
| legacy `oled_cfg` | separate file, expected 262-byte OledConfig on target ABI | Old-format recovery when version scalar absent; onLoadState | Historical format; current code migrates from it | Retain until new migration verified; deleting saves 0 main bytes |
| `btnFunc<gpio>` (each assigned GPIO) | main int32, 22 | Button role; getButtonFunction used by form, processButton and OLED binding | ButtonParameter::handleResponse | Do not discard role. uint8 saves 3 each with compatible type migration; pack roles into versioned channel blob to save 22 each |
| `cfg` | separate file; packed ConfigData 106 B on ESP8266, 210 B on ESP32 | Hardware/channel graph; loadChannels, ChannelManager, DeviceParameter, templates, I2C form | saveChannels via device/button-type/I2C/template changes | Essential. Shrinking blob saves 0 main bytes. Extend only with versioned migration |
| `ConfigData.channelCount` | 1 byte in `cfg` | Count for channel traversal | device form/template | Required; 0 standalone key cost |
| `channels[i].gpio` | 1 byte per slot in `cfg` | Physical pin selection | device form/template | Required |
| `channels[i].type` | uint8 enum, 1 per slot | Component type and polarity | device form/template | Required |
| `channels[i].group` | 1 per slot | Relay/group associations and numbering | device form/template | Required for standard elements; panel roles do not make it globally removable |
| `channels[i].buttonType` | 1 per slot | Monostable/bistable/motion setting in form | ButtonParameter::handleResponse | Audit runtime application separately: current processButton does not directly apply this field for standard buttons, panel forces monostable. Removing affects schema; saves 0 main bytes |
| `channels[i].suplaChannelNumber` | 1 per slot | Stable SUPLA identity and related-channel mapping | device form/template number allocation | Do not renumber or delete as space cleanup |
| `ConfigData.i2cSensorCount` | 1 byte in `cfg` | I2C list length | I2C form/template | Required |
| `i2cSensors[i].type` | uint8 enum, 1 per slot | Sensor/display type | I2C form/template | Required |
| `i2cSensors[i].enabled` | bool, 1 per slot | Enable switch | I2C form/template | Required |
| `i2cSensors[i].suplaChannelNumber` | 1 per slot | Stable channel number | I2C form/template | Required |
| `dl0_v1`; ESP32 additionally `dl1_v1`..`dl3_v1` | separate file, 260 bytes/slot | DirectLinks::load; URL polling | DirectLinks configuration form, setBlob | Required if used; 0 main-byte savings by deleting |
| DirectLinks Settings.url | 256 bytes inside preceding file | Endpoint + potential access credentials | Same form | Do not expose or discard; no inline String entry |
| Settings.interval/type/enabled | 2+1+1 bytes inside file | Poll rate, value decoder, enabled flag | Same form | Keep; 0 main-byte saving |
| `auth_user`, `auth_pass` | main strings, 19+L each | EspWebServerAuth and auth form | AuthParameters::handleResponse | Required for configured web auth; not redundant with SUPLA device authkey/cfgpass |
| `local_web_server` | main uint8, 19 | setup()/server availability after connection | LocalWebServerParameter via CustomCheckboxParameter, including unchecked submission | Preserve setting; omission only with proven default-equivalent behavior |
| HLW energy / current, voltage, power multipliers / currentWhen | EEPROM sequential state; main cost 0 | HLW_8012::onLoadState | onSaveState | Preserve calibration/counters; currently feature disabled, not a 1024-byte target |
| CSE energy / current, voltage, power multipliers | EEPROM sequential state; main cost 0 | CSE_7766::onLoadState | onSaveState | Same; no main savings |
| cfgGet*/cfgSet* helpers | No independent key schema; callers supply key | application readers | getters may materialize defaults; setters persist | Calls indexed separately; generic helper existence is not an extra stored item |
| Panel FSM, selected screen, pending confirmation, panelHvac pointer | RAM only | OLED callbacks | Button event handlers | No persisted keys; no main savings |
| Template selection / UpdateURL constants | Templates write `cfg`; URLs/constants are compiled data unless explicitly passed to storage | TemplateParameter / update code | saveChannels for template result | No extra template-name/update-URL key inferred from a UI field or C++ variable |

ConfigData math: 2 count bytes + 5*MAX_CHANNELS + 3*MAX_I2C_SENSORS. Capacities are 16/8 on ESP8266 and 32/16 otherwise. OledConfig is type(1)+brightness(1)+two uint16(4)+8*32 text(256)=262 bytes.

## Framework-owned keys and indirect parameter persistence

`Storage::Config` is the interface, `LittleFsConfig` the active backend. The following keys are not separate copies in each class. Exact source references and wrapper users are in items.csv. Missing keys are not necessarily written on read: inspect each default path.

| Key / family | Cost in main config | Writer | Reader / why | Can remove? |
|---|---|---|---|---|
| `guid` | 34 (16-byte inline blob) | KeyValue::generateGuidAndAuthkey / Config::setGUID | SuplaDevice registration | No: changing creates a different identity |
| `authkey` | 34 (16-byte inline blob) | generation / Config::setAuthKey | SUPLA authentication | No |
| `devicename` | 19+L | Config::setDeviceName; UI/provisioning consumers | device identity display/AP/registration | Optional only if default/generated name acceptable |
| `devicemode` | 22 | Config::setDeviceMode / SuplaDevice mode transitions | boot/configuration behavior | Preserve semantics; do not delete blindly |
| `wifissid`, `wifipasswd` | 19+L each | WifiParameters through Config setters | WiFi network implementation | Essential for WiFi operation |
| `altwifissid`, `altwifipasswd` | 19+L each | WifiParameters / Config setters | backup network selection | Remove only when unused; suppress future empty writes |
| `suplacommproto`, `mqttcommproto` | 19 each | ProtocolParameters / Config setters | protocol enable checks | Preserve active protocol and defaults |
| `suplaserver`, `email` | 19+L each | ProtocolParameters through Config | SUPLA registration | Essential for cloud mode |
| `suplaport` | 22 | Config::setSuplaServerPort / provisioning | Config::getSuplaServerPort / protocol | Default omission only after checking getter fallback |
| `mqttserver`, `mqttuser`, `mqttpasswd`, `mqttprefix` | 19+L each | ProtocolParameters / Config MQTT setters | MQTT protocol | Remove only when MQTT unused and reconfiguration behavior preserved |
| `mqttport`, `mqttqos` | 22 each | Config MQTT setters | MQTT protocol | Same |
| `mqtttls`, `mqttverify`, `mqttauth`, `mqttretain` | 19 each | Config MQTT setters | MQTT transport/publishing | Same; do not weaken active security |
| `security_level` | 19 | ProtocolParameters | protocol/security selection consumers | Preserve; not a cosmetic flag |
| `cfgpass` | 48-byte SaltPassword separate file, 0 | Config::setCfgModeSaltPassword / config provisioning | config access security | No main savings; not same password as `auth_pass` |
| custom CA / MQTT CA | separate PEM files, 0 | LittleFsConfig::setCustomCA/setMqttCA | TLS/protocol form | Do not confuse Config base-class string fallback with backend overrides |
| `swupdateurl` | 19+L | Config::setSwUpdateServer | update logic | Remove only unused custom override |
| `swUpdNoCert`, `swupdatebeta` | 19 each | Config setters / update UI | update policy | Default omission needs semantic/security review |
| `ota_mode` | 19 | Config::setAutoUpdatePolicy / migration | auto-update policy | Keep user policy; conditional stale/default cleanup |
| `wifi_cfg`, `eth_cfg` | 42 each: NetifConfigBlob is 24, below 32-byte threshold | Wifi/EthernetParameters through saveNetifConfig | network interface initialization | Important inline blobs; DHCP default omission can save 42/interface if proven equivalent |
| WiFi/Ethernet disable tags | 19 each; literal values/references in tags.csv | network parameter forms | network init | Preserve enabled/disabled behavior |
| `devcfg_chng` | 19 | Config set/clear device change flag | remote-device config sync | Not disposable: server synchronization |
| `<channel>_cfg_chng` | 19/channel | Config set/clear channel change flag | channel/server sync | Keep pending updates; zero still stored unless changed implementation |
| `<channel>_fnc` | 22/channel | Config::setChannelFunction and component/form setters | runtime channel function selection | Required for configured functions; not simply hardware ChannelType duplication |
| `<channel>_hvac_cfg` | large protocol blob, separate file, 0 | HvacBase::saveConfig; HTML setters/server updates feed it | HvacBase::onLoadConfig | Keep every algorithm, safety, temperature and association field |
| `<channel>_hvac_weekly`, `<channel>_hvac_aweekly` | 356 bytes each in separate files, 0 | HvacBase::saveWeeklySchedule | onLoadConfig and schedule processing | No main savings; alternative schedule conditional on HVAC function |
| `<channel>_weekly_chng` | 19/channel | saveWeeklySchedule / server acknowledgment | schedule-sync path | Preserve pending sync; potential zero-default omission only with reviewed protocol behavior |
| HVAC runtime values, lastWorkingMode, countdownTimerEnds, lastManualSetpointHeat/Cool, lastManualMode | EEPROM state, 0 | HvacBase::onSaveState | onLoadState; restore mode/nastawy/timer | Not separate Config keys; do not target for buffer reduction |
| `btn_hold`, `btn_multiclick` | 22 each | HTML timing parameters; Button defaults when config loading enabled | Button::onLoadConfig | Current application calls dontUseOnLoadConfig: verify other consumers, then can retire unused global controls/keys; <=44 saved |
| `<button>_btn_type`, `<button>_btn_cfg`, `btn_cfg` | normally int32 22 each; see generic parameter base width | Button config loading / SelectInputParameter-derived forms | Button::onLoadConfig | Old entries may be stale with fixed panel behavior; do not assume channel and button IDs coincide |
| `<channel>_mqtt_at` | int32, 22 | SelectInput/configuration consumers | ActionTrigger::onLoadConfig | Remove only inactive AT customization |
| ActionTrigger activeActionsFromServer | state backend uint32, 0, only if storage enabled | onSaveState | onLoadState | Not main KeyValue occupancy |
| `statusled`, `pwr_led` | 19 each | status/power LED forms; device remote config; default initialization | corresponding LED classes | Persist user behavior; default-only omission candidate |
| `<channel>_* correction/calibration keys` | usually int32 22 each; exact keys in index | ChannelCorrection/form or sensor configuration | correction/sensor element | Preserve calibration; stale absent sensors only |

### Remaining framework capabilities: conditional, not automatically live

These are included in the inventory even when not instantiated by this application. Each indexed key retains its readers/writers. All have the serialized type rule above; removal is permitted only after confirming that the feature and stored instance are absent. No savings are counted merely because a flag is currently disabled.

| Tag families | Purpose / owners | Removal / cost rule |
|---|---|---|
| `bright`, `adj_auto_br`, `home_screen`, `scr_delay_t`, `scr_delay`, `disable_ui`, `min_temp_ui`, `max_temp_ui`, `min_bright` | Framework UI settings; individual HTML parameters and RemoteDeviceConfig, unlike application `oled_*` | Do not conflate with app OLED settings; 19 or 22 each according to indexed calls |
| `volume`, automatic-time-sync tag | Volume/time UI and device config/clock | 19 each when stored as uint8; conditional feature |
| `em_ct`, `em_led`, `em_led_vl`, `em_led_vh`, `em_led_pl`, `em_led_ph` | Electricity-meter CT type/phase LED thresholds | 19/22 each by type; retain calibration and thresholds for active meters |
| `rgbw_btn`, `pwm_freq`, `lgc_mig` | RGBW button mapping/PWM and migration marker | 22 for uint32 PWM; others per ledger; no deletion of migration flag without checking retry behavior |
| `rs_cfg`, `usd`, `bud`, `rs_margin`, `rs_ot`, `rs_ct`, `fb_tilt`, `fb_type`, `tilt_cfg` | Roller-shutter/facade-blind configuration and legacy migrations | Scalars 19/22; blobs use B<32 rule; associated runtime travel state may instead use EEPROM |
| `oc_thr`, `on_dur` | Relay overcurrent and duration | Preserve protection; inactive-instance cleanup only |
| `srv_invrt`, `bs_cfg`, `container`, `valve_cfg` and container warning/alarm/mute keys | Binary/container/valve behavior, server inversion and safety | Separate blobs if >=32, otherwise inline; indexed fields/owners determine type |
| `modbus_cfg`, `thermal_cfg`, `input_act`, `ds_sensor` | Modbus, thermal protection, input activation, DS18 sensor options | Threshold-based blob location; safety configs not disposable |
| Other literals/dynamic prefixes in items.csv | Library-specific settings, alternative platform stores, examples and tests | Unresolved candidates must not be treated as orphan keys or assigned speculative savings |

## HTML parameters versus persisted data

HTML field IDs alone are not persistence keys. In particular most fields in `hvac_parameters.cpp` call HvacBase setters and are saved as members of `TChannelConfig_HVAC`, not one key per temperature/hysteresis field. The full structure field list is in structures.md; writer is HvacBase::saveConfig and reader is onLoadConfig/control logic for every member. Nested `Temperatures` stores temperature values plus presence information; schedule Program/Quarters have separate schedule-blob ownership. Removing these fields has **0 main-config savings** and risks protocol incompatibility.

Generic parameter costs:
- CustomCheckboxParameter reads getUInt8 and writes setUInt8 (including unchecked form fields): 19 bytes per instantiated tag.
- CustomTextParameter uses string storage: 19+L.
- SelectInputParameter defaults to 32-bit storage unless configured otherwise: 22 or 19 bytes. setTag supplies the actual key; tags.csv contains indirect constructors.
- ButtonMulticlickParameters and ButtonHoldTimeParameters exist under SUPLA_BUTTON in main.cpp even though application-created buttons bypass onLoadConfig.
- UI classes/labels/options also use RAM; changing their persistence does not automatically free those allocations.

## Prioritized optimization plan

Savings below are from the CURRENT schema, not additive across alternative implementations of the same item.

| Priority | Change | Main-config savings | Risks / prerequisites |
|---|---|---|---|
| P0 | Obtain size-only ledger of actual configuration at 2048; exercise all forms and max supported channels | 0; establishes S and stale keys | Use optional offline decoder, no values exposed. No guarantee from compiler RAM report |
| P1 | Consolidate OLED version+settings+8 texts into versioned blob >=32 (e.g. new `oled_v2`) | **256–504 B** if all current keys present | Direct blob writes bypass saveWithDelay and have no `.bak`; implement migration/verification and preserve pending-vs-boot names |
| P2 | Move `btnFunc<gpio>` into versioned channel blob or separate >=32-byte roles record | **22*N B**; three panel buttons **66 B**, eight **176 B** | Map by GPIO, not slot order alone; migrate old fixed-size cfg blob safely; preserve channel numbers |
| P3 | Remove unused global button timing storage and corresponding ineffective controls after consumer verification | **0–44 B** | Only if all relevant buttons bypass onLoadConfig and no other consumers need keys |
| P4 | Omit and erase unused alternate WiFi credentials | **0 to 38+Lssid+Lpass B** | Preserve backup-network functionality if configured |
| P4 | Omit and erase unused MQTT-only settings | **0 to 196 + sum(Lserver,Luser,Lpassword,Lprefix) B** for four strings, two int32s and four int8 flags | Does NOT include mqttcommproto; preserve protocol-off semantics. Submitting forms must not recreate defaults |
| P4 | Drop DHCP-default NetifConfigBlob when missing means equivalent DHCP | **0–42 B per interface** | Verify all startup/default/migration paths; static addressing must remain persisted |
| P5 | Explicit orphan cleanup after removed GPIO/channel features and confirmed completed migration | **19/22/19+L per actual key** | Runtime ledger required; keep keys for temporarily disabled features unless user chooses permanent removal |
| Alternative to P1 | Only omit empty OLED strings | **19*E B**, max **152 B** | Existing form fallback can resurrect boot names, and migration currently creates empty keys; change all writers/readers consistently |
| Alternative to P2 | Change btnFunc int32 to uint8 | **3*N B**, three buttons **9 B** | KeyValue enforces stored type; erase/recreate or typed migration, not merely replacing setter |
| Low priority | Pack five OLED scalar values into 6–7-byte inline blob while leaving strings | **79–80 B** | 104 old scalar bytes minus 24–25 new; worse than P1, do not add on top of P1 |
| Not useful | Shorten key names | **0 B** | Fixed-width 15-byte key field |
| Not useful | Shrink cfg/HVAC/schedule/DirectLinks large blobs | **0 B** | Already separate files; may affect file size or object RAM, not main buffer |
| Not useful | Remove `.bak` or increase save delay | **0 B** | Same buffer reused; removing backup sacrifices recovery |

A new button-role blob must be explicitly >=32 bytes: a three-entry 6-byte blob would remain inline and save only 42 bytes (66-(18+6)), NOT all 66. Extending the already separate channel configuration avoids this threshold issue, but requires a versioned format/loader.

### Migration and RAM constraints

1. Keep 2048 while migrating; a pre-existing file >1024 cannot be loaded after lowering the constructor, even if migration code would have made it smaller.
2. Load new version if valid; otherwise read old scalar keys plus old OLED blob fallback. Preserve all eight names and actual current values.
3. Write new data, read back/validate, then erase the old KeyValue entries and persist. Do not erase data first: LittleFsConfig's large-blob setter erases an inline entry before file write and does not verify write count.
4. Avoid re-saving boot-time `oledConfig.text` over new form values. Current code intentionally keeps displayed names unchanged until reboot while showing pending names in HTML.
5. Batch writes; do not write a complete large blob for every unrelated field submission. Separate-file blobs are written immediately, not by delayed commit.
6. Do not introduce another permanent 262-byte RAM mirror just to save serialized space. Use existing data where semantics allow, bounded temporary buffers or a carefully versioned per-text-file design. Keep peak form/migration RAM distinct from steady RAM.
7. Validate the complete device configuration (including a second HVAC on ESP8266, both schedules, all text names, web authentication, network settings and standard button settings) against a budget, preferably <=900 bytes for modest headroom.
8. Then lower to 1024 and verify boot, backup recovery, saving all forms, configuration entry/exit and interrupted write behavior. Do not infer success from a successful compile.

Estimated post-change size for three buttons: **S_new = S_actual - (256+sum(L_i)) - 66**, assuming all 13 OLED keys and three role keys are present and removed. Thus P1+P2 saves 322–570 B. If actual S is 1500 with short/empty names, 1178 B still does not fit; the constructor's 2048 capacity is not the current size.

The supplied error proves a failed 19-byte entry could not fit after 1016 serialized bytes, hence at least 1035 bytes would be required for that particular successful prefix plus one entry. It does NOT prove the full configuration is 1035 or reveal all missing keys; the serializer continues after failures. The four shown lines cannot reliably be summed as one complete transaction.

## Reproduction / validation

`python docs/persistence-audit/inventory.py` regenerates source indexes without compiling.

`python docs/persistence-audit/inventory.py --snapshot <local-copy-of-supla-dev.cfg>` additionally creates snapshot-sizes.csv. The input file contains credentials; keep it local and do not commit it. The output records only key/type/byte counts. A snapshot from an already failed save cannot recover omitted settings or prove their former size.

No real-device snapshot was available for this audit. Per-key fixed overhead and application schema bounds are source-derived; runtime occupancy, removability of historical entries, ABI-dependent heap figures and final 1024 fit are explicitly not measured.
