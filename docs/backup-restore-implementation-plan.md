# Backup / Restore: Phase 1 implementation plan

Status: implementation not started. This applies the approved
[revision-2 design](backup-restore-design.md), narrowed by the current request to
the same hardware, board profile and MCU family. It does not authorize hardware
migration or raw EEPROM backup. Runtime state remains excluded; only classified
user configuration and calibration records are durable backup inputs.

## Required source changes and current authorization boundary

The current application uses `Supla::LittleFsConfig` and `Supla::Eeprom` directly.
`Storage::WriteState()` accepts opaque bytes; it cannot determine whether a
duration is a user preference or a remaining timer. A complete implementation
requires field classification where components serialize their data, rather than
feature-specific logic in BackupService.

The project instruction in [AGENTS.md](../AGENTS.md) says:

> Do not modify generated files, `managed_components/`, or third-party library
> code unless the user explicitly names that file or directory.

The following library changes are required for the selected integration and need
explicit authorization for `lib/supla-device/src/supla/`:

| Source | Concrete change |
|---|---|
| `storage/storage.h`, `storage/storage.cpp` | Add typed record registration/read/write through the storage interface; prevent fallback to opaque EEPROM writes after layout activation; propagate storage failures to the caller. |
| `storage/littlefs_config.h`, `storage/littlefs_config.cpp` | Expose checked flush/quiescence and non-formatting recovery behavior. Existing `void commit()` and automatic formatting are insufficient for a verified snapshot/restore transaction. |
| `control/relay.cpp` | Classify configured duration separately from remaining timer/output flags in its storage serializer. |
| `control/action_trigger.cpp` | Persist configured action policy through the typed interface. |
| `control/hvac_base.cpp` | Separate manual user preferences from active HVAC state and deadlines. |
| `control/roller_shutter_interface.cpp` | Separate calibrated travel times from physical position/tilt position. |
| `control/lighting_pwm_base.cpp` | Keep transient lighting state out of the durable A/C store. |

Application-owned changes can implement the shared record store, legacy decoder,
filesystem snapshot/transaction engine, compatibility policy, WebUI, startup gate
and OTA hooks. The HLW/CSE serializers in `src/src/sensor/` must register their
calibration fields and exclude energy counters. None of those changes requires
`backupRelay()`, `backupMqtt()` or similar backup handlers.

## Implementation sequence

1. **Typed storage and activation:** implement the registry-backed A/C blob and
   layout marker; integrate component storage serialization; replace the active
   application EEPROM writer. Decode legacy records only for verified layouts.
   Keep the legacy bytes untouched and block ambiguous migration.
2. **Filesystem engine:** enumerate all included files/directories, stream a tar
   archive with metadata, and validate staged input. Share one filesystem policy
   between export, replacement deletion and rollback. Preserve unknown user files.
3. **Atomic replacement:** journal old/new filesystem generations, perform bounded
   work from the main loop, and recover before `Supla::Storage::Init()`. Prevent
   stale cached configuration writes until automatic restart completes.
4. **Compatibility/protection:** derive board/profile and actual filesystem/OTA
   partition bounds from trusted build/runtime information. Require exact Phase 1
   hardware matches and compatible schemas. Block unverified layouts.
5. **WebUI:** add authenticated backup/download, upload validation and preview,
   progress/status and restore of a retained recovery snapshot. Gate UI/export/
   import with `SUPLA_BACKUP`; storage protection persists across compatible builds.
6. **OTA:** before either URL installation or upload calls `Update.begin()`,
   flush and verify an automatic recovery snapshot. Abort installation on snapshot
   or preservation-check failure. Retain the snapshot when installation fails and
   offer it through the same restore engine.
7. **Validation:** exercise snapshots, identity, replacement deletions, failure
   recovery, exclusion rules and new registered fields. Compile only when the
   user explicitly requests an environment. Physical power-loss/OTA/Stage2 tests
   are required separately from source checks.

Do not ship an apparently successful LittleFS-only backup while legacy calibration
is still stranded in an unclassified EEPROM stream. Fail closed until migration
and protected boundaries have been verified.

## Storage map and exclusion policy

| Store | Contents | Export/restore policy |
|---|---|---|
| `/supla-dev.cfg`, `/supla-dev.cfg.bak` | SUPLA KV settings and fallback | Include both in the snapshot; validate identity/configuration consistency. |
| `/supla/*` | Channel blobs, optional settings and typed A/C store | Include, including future modules using this configuration system. |
| `/custom_ca.pem`, `/mqtt_ca.pem` | Custom trust certificates | Include when present. |
| Other user files/directories | Templates and arbitrary persistent user assets | Include without a feature allowlist. |
| Explicit service namespaces | OTA temporary data, retained recovery archives, transaction workspace, cache, temporary files, logs | Exclude from user archive and configuration replacement deletion. Never classify by a broad suffix such as `.bak`, which would exclude the SUPLA fallback. |
| Legacy EEPROM 0..511 | Mixed legacy records | Read-only known-schema A/C extraction during migration; no raw archive entry. |
| EEPROM 512..800 | Stage2 record | Never export or restore. |
| Entire Stage2 erase unit | Contract plus reserved space | No application restore erase/program operation, including initialization and rollback. |
| Runtime B | Output state, deadlines, positions, counters, diagnostics | Exclude; initialize according to the approved safe startup policy. |

The latest request explicitly permits exclusion of service files from the
LittleFS snapshot. A retained recovery archive must live outside the included
user namespace, so it is neither recursively backed up nor deleted by restore.
The restore transaction must preserve it until the user no longer needs it.

The 1 MiB Stage2 contract names physical EEPROM sector `0xFB000..0xFBFFF` and
LittleFS `0xEB000..0xFAFFF`. The project's default ESP8266 environment instead uses
`eagle.flash.4m1m.ld`; the dedicated 1 MiB environment uses `eagle.flash.1m64.ld`.
Therefore the 1 MiB contract is not a verified map for every build. Do not use its
constants as proof that arbitrary ESP8266 or ESP32 installations are protected.

## Restore workflow

Authenticate, validate the archive and hardware identity, stage and migrate typed
records, reserve space, snapshot old included files, then publish the prepared
journal. Replace the entire included namespace, deleting files absent from the
archive. Preserve excluded service namespaces. Verify the result, publish commit
and restart automatically. Before normal startup, replay an incomplete transaction
back to the old durable snapshot; never initialize a partial configuration.

“Exact copy” covers included durable configuration and user files. It deliberately
does not clone target MAC/chip identity, Stage2 state, logs, temporary files or
runtime outputs/counters. Identity is restored from source GUID/AuthKey, not from
the physical target's identifier. No cross-board pin translation is implemented.

## Included SUPLA data and identity verification

The detailed types and source references are in the
[persistent inventory](persistent-settings-inventory.md). Included durable data:

- GUID and AuthKey, both 16-byte KV blobs; preserve the pair byte-for-byte.
- Account email, SUPLA endpoint/port, protocol enable and TLS verification policy.
- Primary/alternative WiFi credentials, interface settings and IP configuration.
- MQTT endpoint, credentials, protocol/auth/TLS flags, CA, QoS, retain and prefix.
- Custom certificates, device name, durable device settings and access controls.
- GPIO/channel/I2C definitions, applied template configuration/name, template files
  when present, channel functions and persistent synchronization markers.
- Button/ladder policies, sensor bindings/corrections, meter configuration,
  shutter/HVAC configuration and schedules, lighting configuration, OLED settings
  and Direct Links, when stored/configured.
- Typed A user choices and C meter/shutter calibration formerly embedded in EEPROM.
- All other included filesystem user records, including future configuration blobs.

Registration connection status is RAM-only and must be re-established, not
replayed. Legacy location credentials have no persisted active application path.
Cloud account records/history are not device files. An identity test must verify
both matching exported/restored credential bytes and an actual successful server
registration as the original logical device, with the source device offline.

## Risks and flash/RAM impact

| Risk | Required handling |
|---|---|
| Background EEPROM commits | Replace the active writer; protecting only backup code is insufficient. |
| Ambiguous legacy stream | Reject rather than misclassify runtime as calibration. |
| Power loss during file replacement | Durable journal, resumable rollback and startup gate. |
| Mount failure | No automatic format before recovery checks. |
| Wrong board/profile or incomplete fingerprint | Reject Phase 1 restore; MCU family alone is insufficient. |
| Low LittleFS space | Reject before mutation/update, preserving the last valid snapshot. |
| Unknown OTA/Stage2 erase or staging bounds | Reject installation; do not assert recovery preservation. |
| Firmware downgrade ignores new store | Require compatible target schema/layout; reject unknown targets. |
| Secrets in archive | Authenticated access, no secret logging, clear download notice. |

Proposed record storage adds zero KV keys. The optional A/C blob uses a 16-byte
header plus 12 bytes per configured record and its payload, capped at 4096 bytes;
the layout marker adds 8 bytes. Empty slots are not serialized. Binary records
avoid base64 expansion and per-field KV overhead.

Target a 512-byte streaming buffer and bounded parsing; keep descriptors in flash.
Final firmware/RAM sizes are unmeasured until implementation and an explicitly
requested build. Snapshot/restore space must account for live files, rollback,
incoming files, journal, retained OTA recovery archive and LittleFS allocation
overhead. The recovery archive consumes additional space beyond the revision-2
`2*C_old + C_new` transaction estimate. A 64 KiB filesystem may reject large
snapshots safely; there is no guarantee of enough room for every configuration.

## Verification status

Source audit confirms the current GUID/AuthKey/email/server KV path and volatile
registration state; it does not demonstrate successful backup/restore or OTA.
No implementation, build, device round trip, power-loss test or Stage2 recovery
test has been completed. Stage2 source is still required to verify preservation
during rescue. An unverified rescue path must remain blocked, not silently allowed.
