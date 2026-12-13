# v0.5.2 → v0.6.0 Compatibility Notes

- RCC format remains `rcc-v1`; no repack is required solely for v0.6.0.
- Legacy mods can keep using `Audio.playUrl`, `Audio.preload` and `Settings` exactly as before.
- Installed v0.5.x `installed.json` entries load with defaults for new metadata. They are classified conservatively and are never promoted to verified/Level 3 from local manifest content.
- Main-library behavior changes intentionally: installed external games now appear beside built-ins and open through the common `GameHost`.
- Built-in v0.5.x score/stat keys are migrated from QSettings to CBOR once. App UI/config settings remain in QSettings.
- New API use is opt-in. A plugin without lifecycle/i18n/save/settings-schema fields is still valid.

## Offline mod index recovery

On a successful install or removal the host commits `mods/installed.json` first and then refreshes `installed.json.bak`. Starting with a valid older index also creates the backup. When the primary is missing or unreadable, startup checks the backup and validates the referenced packages before repairing the primary. Damaged files are preserved under `installed.json.corrupt-*`. The Mods page reports recovery or incomplete validation. Neither index grants publisher verification or review status.

If both copies are missing or unusable, the host leaves package files in place. It never installs arbitrary RCC files discovered while scanning storage. A backup write failure is reported separately from the already committed operation.

## Same-version reinstall

Every new download goes into its own directory, including a republished version. The atomic index commit selects the new file and records its verified SHA-256. Startup checks that digest before mounting. An interruption before commit leaves the earlier file selected. After commit the new file wins even if the earlier directory is still present. Orphaned finalized files can remain on disk after an interruption. The host does not choose packages by directory order.

Older records without a digest retain path, manifest and compatibility checks. A checksum detects changed bytes but cannot establish who published a package.
