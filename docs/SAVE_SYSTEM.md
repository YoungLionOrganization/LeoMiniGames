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

Schema migrations are an ordered chain registered by the game. Missing migrations fail closed; an old save is not silently relabeled as a newer schema.

Migration/snapshot callbacks and completion notifications are scoped to the current game and JavaScript engine. Retiring either cancels the old request, preserving replacement memory and suppressing stale completion events. A disk commit completed before a notification remains committed to its original game.
