# Save System

Save state is separate from QSettings. Each game stores files under `saves/<gameId>/`. Game IDs and slot names use 1–64 ASCII letters, digits, underscores, hyphens or dots. A trailing dot and Windows device names such as `CON`, `NUL`, `COM1` and `LPT1` are rejected even before an extension.

An existing mixed-case slot keeps its exact spelling. Use that spelling on every platform. A second spelling differing only in case is rejected, including backup-only collisions. Unambiguous portable saves need no conversion. The host refuses ambiguous pairs and linked files or directories without deleting or renaming data. To recover conflicting legacy slots, close the launcher, back up the directory and give each primary and its matching backup a distinct portable stem. Preserve the game ID in the save header.

The host trusts its application data directory. Filesystem checks assume no concurrent external writer replacing paths during a file operation.

`.lmgsave` layout:

1. 8-byte `LMGSAVE\0` magic
2. 32-bit big-endian CBOR-header length
3. CBOR header: format version, game ID, game version, save schema version, UTC timestamp, SHA-256 checksum
4. CBOR map payload

`QSaveFile` provides atomic primary writes. Before replacing a valid primary file, an atomic `.bak` copy is created. `restoreBackup()` validates the backup and required migrations before copying its bytes back, then loads the prepared state into memory. A rejected migration leaves both files and session memory unchanged. The restored file retains its schema metadata until a successful save commits the migrated state, preserving the original backup. Loading verifies magic, game namespace, format, CBOR structure and SHA-256 before exposing data.

### Snapshot limits

`GameSave.set` and migration results support plain maps, lists, strings, byte arrays, numbers, booleans and null or undefined values. Keep JavaScript objects free of cycles, functions and host objects. Each key can contain up to 1,024 UTF-16 units and each string up to 8 Mi units. Values share a budget of 100,000 nodes, 64 nesting levels and 32 MiB including conservative CBOR overhead (nine bytes per value and key, with surrogate pairs counted as six bytes). Replacing a key releases its old budget.

A rejected value leaves the previous value in place and sets `lastError`. Check this before saving. Existing files remain readable. Remove oversized fields or replace them with smaller values before adding data.

Schema migrations run in order. Each callback receives the previous step's output. A missing step, exception or invalid result stops the migration before the host adopts the intermediate state or replaces a file. A retry reads the original stored schema.

The same snapshot limits apply to migration results and ordinary writes. Each top-level value starts at depth zero. The outer map counts toward encoded bytes. Its entries share the node budget. An identity migration preserves nested lists and byte arrays, including at the documented limits.

Migration/snapshot callbacks and completion notifications are scoped to the current game and JavaScript engine. Retiring either cancels the old request, preserving replacement memory and suppressing stale completion events. A disk commit completed before a notification remains committed to its original game.

### Per-game disk limits

The default limit is 128 slots and 256 MiB per game. A primary and its backup share one slot. A backup alone still occupies a slot. The byte limit includes both files, headers and the peak temporary space for atomic replacement. The host can call `GameSave::setStorageLimits(maxSlots, maxBytes)` after activation. Switching games restores the defaults. Games cannot raise limits via QML.

Check the result of save, slot creation and backup restoration and inspect `lastError` on failure. Exceeding quota leaves existing files intact. Older saves remain readable even above the limits. Free space by explicitly deleting unwanted slots or have the host raise the limits before retrying.

If a backup uses the current schema and the restore exceeds quota, the verified active slot keeps its pending changes. Once space is available, retry the checkpoint without reloading the slot. A quota refusal never clears an existing slot protection.
