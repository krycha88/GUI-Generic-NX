# Backup / Restore architecture, revision 2

Status: proposal, not implemented. This supersedes the previous raw EEPROM/state
image proposal. The archive retains `metadata.json` and a complete LittleFS
snapshot. Only EEPROM user configuration and calibration participate in backup.

**No `EEPROM.bin`, raw EEPROM import, or address-based restore API.** Restore
must never call `EEPROM.commit()` or erase/program the flash erase unit containing
Stage2. Skipping bytes 512..800 is insufficient when emulation commits rewrite a
shared erase unit. Power loss during such a commit can affect protected bytes.

## Current EEPROM memory map

All ranges are inclusive. These are logical offsets unless marked physical.

| Current range | Contents | Classification | Backup policy |
|---|---|---|---|
| 0..7 | SUPLA tag/version/section-count preamble | Framing | Never export raw |
| 8..14 | Normal first section's type/size/CRC pair | Framing | Never export raw |
| 15..end of declared state payload | Sequential component records; variable length/order | Mixed A/B/C | Decode known layouts; extract only A/C |
| 512..800 (`0x200..0x320`) | 289-byte `OtaStage2Settings`, ESP8266 contract | D | Always excluded |
| 801..1023 | Remaining ESP8266 emulation buffer | Reserved/unknown | Excluded |
| Physical `0xFB000..0xFBFFF` | Whole 4096-byte EEPROM sector, ESP8266/ESP8285 1 MiB contract | Protected Stage2 erase unit | No restore erase/program anywhere in this unit |

The legacy payload is **not proven to end before 512**. These rows describe the
serializer, not disjoint allocations. Reject automatic legacy migration when
its declared payload extends beyond 511. A valid CRC does not establish layout.

The application uses `EEPROM.begin(1024)` on ESP8266 and `EEPROM.begin(512)` on
ESP32. These are emulation sizes, not independent physical erase units. ESP8266
physical addresses must never be assumed for ESP32.

Sources: [storage.h](../lib/supla-device/src/supla/storage/storage.h),
[simple_state.cpp](../lib/supla-device/src/supla/storage/simple_state.cpp),
[eeprom.cpp](../lib/supla-device/src/supla/storage/eeprom.cpp),
[main.cpp](../src/main.cpp), [ota_contract.h](../update/stage2/src/ota_contract.h).

## Proposed memory layout and ownership

Do not subdivide 0..511 into writable A/B/C regions: they would still share an
erase unit with Stage2. Retire application writes to the shared sector instead.

| Proposed region/store | Owner | Contents | Backed up | Restore writes |
|---|---|---|---|---|
| Legacy EEPROM 0..511 | Read-only legacy adapter | Old mixed component records | Decoded A/C fields only | Never |
| EEPROM 512..800 | Stage2 recovery service | Existing recovery contract, unchanged ABI | Never | Never |
| EEPROM 801..4095, including bytes beyond the emulation buffer | Stage2 reserved erase-unit space | Future recovery expansion/unused bytes | Never | Never |
| LittleFS `/supla/persist.v1` | Typed configuration store | Variable-length A/C records formerly mixed into EEPROM | Yes, within snapshot | Validated filesystem transaction |
| LittleFS `/supla/layout.v2` | Storage owner | 8-byte layout activation marker | Yes | Publish with configuration transaction |
| RAM | Runtime provider | B: outputs, positions, countdowns, counters, diagnostics | Never | Initialize through safe component startup policy |
| Firmware registry | Schema owner | Field IDs, classes, types, defaults and migration functions | Registry identifier only | Never from archive |

For ESP32, use the same logical abstraction with its actual backend protection
boundaries. A/C still goes to LittleFS; restore never commits ESP32 EEPROM
emulation either. No new physical partition allocation is assumed.

Runtime is RAM-only in this proposal, so it is no longer retained across power
cycles after layout activation. This includes local accumulated energy counters.
If their persistence is required later, allocate a separate store outside both
LittleFS and Stage2 erase units through an explicit layout change. That store
must remain excluded from backup. Do not relabel counters as calibration.

Stage2 remains the sole recovery writer. Refreshing its contract for a later
rescue is a separate operation, not part of restore. Restoring normal WiFi
settings does not overwrite the target's Stage2 copy of WiFi credentials.

## EEPROM abstraction and classification

Proposed `EepromStore` is a compatibility facade for logical records, not an
address space. Components address stable `(fieldId, instanceId)` keys. A/C route
to the typed LittleFS store, B to RAM. BackupService receives no D writer; a
separate Stage2 service owns recovery writes. This abstraction is not implemented.

Each firmware descriptor defines class, wire type, version, maximum length,
default, validator, hardware applicability and migrations. Registering an A/C
field automatically includes its configured value in backup. There is no second
export/import allowlist. The trusted registry determines classification; uploaded
metadata cannot promote B/D to A/C. Unknown IDs/classes block restore until a
compatible registry or migration adapter is available.

| Class | Existing examples | Backup/restore treatment |
|---|---|---|
| A: User configuration | Configured relay impulse/staircase interval; user-selected HVAC manual setpoints/mode preferences; configured action-trigger mask | Restore intentional persistent choices after schema/channel validation |
| B: Runtime state | Relay ON/OFF; remaining countdown; active HVAC output/mode/deadline; RGB/brightness state; shutter/tilt position; accumulated energy; registration state | Exclude; restart with safe defaults and no timer resumption |
| C: Calibration | HLW/CSE current/voltage/power multipliers; HLW selector polarity; shutter opening/closing travel times | Restore only with established physical calibration compatibility |
| D: Stage2 recovery | Magic/size/flags; rescue WiFi; options hash; builder URL; board/profile; activity LED GPIO; CRC | Exclude; target bytes untouched |
| B diagnostics | Boot counters, crash information, temporary health/error records | Exclude; this proposal adds no such counters |

Classification is per field, not per struct. The saved relay duration can be a
configured interval (A) or remaining countdown (B); decode function/flags first.
Split shutter timing (C) from position (B), meter multipliers (C) from energy (B),
and HVAC manual preferences (A) from active/timed operation (B). Do not continue
backing up complete `onSaveState()` memory blocks.

Existing LittleFS GUID/AuthKey, SUPLA server/email, WiFi/MQTT credentials, CA
files, GPIO, channels, sensors and other settings remain in their existing files.
Do not duplicate those settings into the new A/C blob.

## Backup structure and complete LittleFS snapshot

Use an uncompressed streaming `.tar` container with regular files only:

```text
GUI-Generic-NX-backup.tar
  metadata.json
  littlefs/supla-dev.cfg
  littlefs/supla-dev.cfg.bak
  littlefs/custom_ca.pem             # if present
  littlefs/mqtt_ca.pem               # if present
  littlefs/supla/cfg
  littlefs/supla/layout.v2            # committed storage layout marker
  littlefs/supla/persist.v1           # if A/C records exist
  littlefs/...                       # every other existing user file
```

Take the complete snapshot at a quiescent, committed filesystem boundary before
creating staging files. Include all files byte-for-byte, paths, and empty-directory
information in metadata. Include the existing fallback configuration copy too.
This is a logical filesystem snapshot, not a raw partition image.

Future runtime, boot/crash and Stage2 data must not be stored on LittleFS;
otherwise a complete snapshot and their exclusion would contradict one another.
Reserve `/.br/` for restore bookkeeping. Refuse backup while a pending transaction
or retained rollback snapshot occupies that namespace; finish cleanup first.
Service files never belong to a snapshot boundary.

If legacy firmware placed prohibited data on LittleFS, require a known migration
removing/relocating it before backup. Unknown user files are preserved, but their
classification cannot be guessed. Unsupported firmware/storage schemas block a
claim of policy-compliant export rather than silently filtering a complete snapshot.

Illustrative `metadata.json` (no actual payload files implied):

```json
{
  "format": "GUI-Generic-NX-backup",
  "archiveVersion": 2,
  "configurationVersion": 2,
  "recordSchemaVersion": 1,
  "createdAt": "2026-09-22T12:00:00Z",
  "clockSource": "browser",
  "firmware": {"version": "example", "features": ["SUPLA_BACKUP", "SUPLA_RELAY"]},
  "hardware": {"soc": "esp8266", "board": "example", "profile": "example", "flashBytes": 1048576},
  "eepromPolicy": "typed-user-and-calibration-only",
  "registryId": "example-schema-1",
  "summary": {"channels": 1, "sensors": 0, "template": "example"},
  "directories": ["/supla"],
  "files": [
    {"path": "/example.bin", "entry": "littlefs/example.bin", "bytes": 3, "crc32": "352441c2"}
  ]
}
```

Use `createdAt: null` and `clockSource: "unknown"` without a reliable clock.
The earlier archive v1 was a proposal, not a deployed format. Do not claim an
existing v1 converter or accept arbitrary raw EEPROM files as supported backups.
Metadata cannot choose addresses, weaken protection or classify records. CRC32
checks corruption, not authenticity. Backups contain secrets; require authenticated
export/import and label downloaded credentials. Preserve source GUID/AuthKey for
logical device replacement; do not overwrite target hardware identifiers.

## Restore workflow and power-loss recovery

1. Authenticate; validate versions/registry, bounded metadata, entries, lengths,
   checksums and hardware/features. Reject raw EEPROM payloads, prohibited record
   classes, duplicate/colliding paths, traversal, links, device nodes and `/.br/`.
2. Show date, firmware, model and configuration summary. For different hardware,
   show a supported GPIO mapping and calibration applicability warning. Reject
   unknown/unsafe mappings rather than partially restoring settings.
3. Suspend configuration writers and backup/update operations. Stage files under
   short indexed names in `/.br/`. Migrate staged A/C through the trusted registry
   and validate all resulting settings before changing live files.
4. Verify space for old/new durable configurations and journal. Preserve a verified
   old configuration snapshot, including files absent from the incoming archive.
   There is no EEPROM image or runtime rollback image.
5. Atomically publish a checksummed prepared journal. Enter maintenance mode:
   stop normal component processing and stale cached writes. Apply files in
   bounded resumable steps, including deletions and directory changes.
6. Verify complete readback, then atomically publish a committed decision. Never
   invoke the raw EEPROM/Stage2 writer. Report success and schedule automatic
   restart with `millis()`.
7. Before `Supla::Storage::Init()` or component startup, roll back an unfinished
   transaction by idempotently replaying the old durable configuration. Verify a
   committed transaction before initializing B to safe defaults. Do not energize
   outputs, assume shutter position or resume timers from legacy runtime bytes.
8. After successful boot validation, clean up rollback/journal files resumably.
   Failed recovery keeps the startup gate closed and exposes recovery; never
   format LittleFS or start normal operation with mixed old/new configuration.

Atomicity covers all durable A/C and filesystem settings. B is deliberately not
restored on success or rollback. LittleFS rename durability and journal failure
handling require platform testing. With no protected-unit erase/program calls,
restore power loss cannot trigger a restore-originated Stage2-sector rewrite.
Concurrent OTA/Stage2 writes must be prohibited during the transaction.

## Permanent Stage2 isolation

- Protect the full erase unit, including unused bytes, using a trusted layout.
  Never allocate application fields there, regardless of future record growth.
- Backup/restore receives only a filesystem transaction interface and typed
  registry, not an EEPROM, raw-flash or Stage2 writer handle.
- Replace the application's sequential `Supla::Eeprom` writer when activating
  this layout. Wrapping only BackupService would leave background state saves
  able to rewrite the shared sector.
- Build checks must reject raw EEPROM/flash writes outside the Stage2 backend.
  Assert layout bounds and nonoverlap. Initialization, reset, rollback and cleanup
  must obey the same zero-write protection rule as successful restore.
- Stage2 is the only recovery writer; archive schema migrations cannot change
  its ABI, region ownership or protection boundaries.
- Block downgrade to legacy writers after activation unless target firmware
  supports this layout. A marker cannot stop old code that ignores it: enforce
  compatibility in the OTA/Stage2 path as well.

Gate export/import/UI under `SUPLA_BACKUP`. Storage compatibility and Stage2
protection cannot disappear when this optional feature is disabled: every firmware
accepted after layout activation must read the new store and retain isolation.
The storage transition is explicit and separate from toggling backup UI.

These are proposed invariants, not guarantees already enforced by current code.
Stage2 source remains necessary to verify rescue boundaries and implement updater
compatibility enforcement. Its declared application range overlaps LittleFS;
rescue preservation of that filesystem is a separate unresolved integration.

## Migration and automatic participation of new fields

The initial transition uses a read-only legacy decoder before normal storage
initialization. Require a supported source firmware/state schema, exact channel
order, valid framing/CRC, a payload ending before 512, and valid field semantics.
Size alone is insufficient. Reject ambiguous layouts and require a supported-source
upgrade/export rather than guessing offsets or scanning Stage2 for calibration.

Extract A/C, discard B, and never copy D into export buffers. Stage `persist.v1`
and verify it, then atomically publish `/supla/layout.v2` to activate the layout.
The marker is 8 bytes: magic[4], layout uint16 and CRC16 over the first 6 bytes.
It is present even when there are no A/C records, preventing repeated legacy
import for an empty collection. Before activation, an interrupted first migration
may replace an orphan staged blob; after activation, never fall back to legacy.
Leave
legacy EEPROM untouched. The committed marker is authoritative; missing new fields
must not cause stale legacy re-import. Interrupted migration retries safely from
unchanged legacy data. Later backup begins only after this transition completes.

Use stable field IDs and logical instance IDs, not addresses or declaration order.
A new registered A/C field automatically exports/imports when configured. Defaults
are omitted. Require all new fields to use the facade; static checks and registry
coverage tests prevent bypass. Arbitrary raw writes cannot participate safely by
inference alone.

Each release supplies ordered deterministic migrations for known record versions.
Missing additive fields use defaults without allocating records. Renames retain
IDs; incompatible meanings/types require versioned conversion or new IDs. Reject
unknown newer required fields/registries, never silently drop or reclassify them.
Future EEPROM settings grow the variable-length file, not the Stage2 memory map.

Hardware adapters must translate logical instances and every pin-dependent key,
not only channel GPIOs. Reuse existing symmetrical template mappings. Calibration
requires supported equivalent physical hardware; otherwise reject full restore
or explicitly require recalibration. Runtime state never activates outputs during
migration.

## Compact storage model and ESP8266 budget

Add **zero new KeyValue entries**. Keep existing KV settings and use one optional
versioned binary file for new A/C records, not per-field/per-slot keys or files.
Proposed encoding uses explicit little-endian wire values, not C++ struct padding:

- Header: 16 bytes: magic[4], schema uint16, header size uint16, generation uint32,
  record-area CRC32 uint32.
- Present record: 12-byte header: field ID uint32, instance ID uint16, record
  version uint16, payload length uint16, wire type uint8, reserved-zero uint8;
  then payload. Class comes from the trusted registry.
- Empty collection: no file. One P-byte record: `28 + P` bytes. N records:
  `16 + 12*N + sum(payload sizes)` bytes. One 8-byte coefficient costs 36 bytes;
  three such coefficient fields cost 76 bytes. The layout marker adds 8 bytes
  once per device, including an otherwise empty collection, plus filesystem overhead.
- Proposed initial cap: 4096 bytes total, rejecting writes above that limit.
  This is a design limit, not measured usage; never preallocate unused capacity.

The old fixed/order-dependent EEPROM image mixes excluded data and cannot grow
safely around Stage2. The compact blob stores only configured A/C fields, avoids
per-key overhead, and removes that collision. Binary payloads are about 25% smaller
than base64 before JSON field overhead; retain readable JSON for metadata.

For regular-file sizes S, tar size is
`1024 + sum(512 + 512*ceil(S/512))`, including metadata as a regular file. The
A/C blob occurs once, inside the snapshot. On-device staging stores file bytes,
not tar padding. Worst-case restore space is conservatively
`2*C_old + C_new + journal/filesystem overhead`, for live, rollback and incoming
configurations. With 64 KiB LittleFS in the 1 MiB recovery contract, measure actual
free space and reject insufficient-space restores before any live change.

Target a 512-byte I/O buffer, bounded parsing and one record header at a time;
keep descriptors in flash. Do not load an entire archive/blob into ESP8266 RAM.
Measure final parser RAM and filesystem allocation overhead during implementation.

## Verification required before release

Test field classifications, mixed legacy records, registry coverage, migrations,
malicious metadata/paths, checksums and low-space failures. Seed Stage2/reserved
bytes with sentinels and instrument flash erase/program calls: assert zero calls
intersecting protected units during restore, initialization, migration, rollback
and cleanup. Equal bytes after an erase/rewrite would not prove safe isolation.

Inject power loss at every durable step and repeatedly during rollback. Verify
A/C consistency, startup gating, safe B defaults and intact Stage2. Verify a newly
registered A/C field participates automatically, B/D cannot be exported, and a
snapshot covers the complete committed filesystem while refusing service data.
Test downgrade rejection and real Stage2 rescue once its source is available.

No firmware implementation, compilation or hardware validation is included in
this architecture-only deliverable.


