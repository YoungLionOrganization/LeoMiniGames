# Save System

Save state is separate from QSettings. Each game is sandboxed under `saves/<gameId>/` and slot names are restricted tokens.

`.lmgsave` layout:

1. 8-byte `LMGSAVE\0` magic
2. 32-bit big-endian CBOR-header length
3. CBOR header: format version, game ID, game version, save schema version, UTC timestamp, SHA-256 checksum
4. CBOR map payload

`QSaveFile` provides atomic primary writes. Before replacing a valid primary file, an atomic `.bak` copy is created. `restoreBackup()` validates the backup and required migrations before copying its bytes back, then loads the prepared state into memory. A rejected migration leaves both files and session memory unchanged. The restored file retains its schema metadata until a successful save commits the migrated state, preserving the original backup. Loading verifies magic, game namespace, format, CBOR structure and SHA-256 before exposing data.

### Snapshot limits

`GameSave.set` and migration results support plain maps, lists, strings, byte arrays, numbers, booleans and null or undefined values. Keep JavaScript objects free of cycles, functions and host objects. Each key can contain up to 1,024 UTF-16 units and each string up to 8 Mi units. Values share a budget of 100,000 nodes, 64 nesting levels and 32 MiB including conservative CBOR overhead (nine bytes per value and key, with surrogate pairs counted as six bytes). Replacing a key releases its old budget.

A rejected value leaves the previous value in place and sets `lastError`. Check this before saving. Existing files remain readable. Remove oversized fields or replace them with smaller values before adding data.

Schema migrations are an ordered chain registered by the game. Missing migrations fail closed; an old save is not silently relabeled as a newer schema.

Migration/snapshot callbacks and completion notifications are scoped to the current game and JavaScript engine. Retiring either cancels the old request, preserving replacement memory and suppressing stale completion events. A disk commit completed before a notification remains committed to its original game.

### Per-game disk limits

The default limit is 128 slots and 256 MiB per game. A primary and its backup share one slot. A backup alone still occupies a slot. The byte limit includes both files, headers and the peak temporary space for atomic replacement. The host can call `GameSave::setStorageLimits(maxSlots, maxBytes)` after activation. Switching games restores the defaults. Games cannot raise limits via QML.

Check the result of save, slot creation and backup restoration and inspect `lastError` on failure. Exceeding quota leaves existing files intact. Older saves remain readable even above the limits. Free space by explicitly deleting unwanted slots or have the host raise the limits before retrying.
