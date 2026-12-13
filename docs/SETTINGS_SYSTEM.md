# Settings System

Global application preferences continue to use `SettingsManager`/QSettings. Plugin preferences use `GameSettings`, which automatically prefixes keys with `games/<gameId>/settings/`.

Good settings: difficulty, music/SFX preference, sensitivity, hints, control layout, particles, camera shake.

Not settings: level, coins, inventory, campaign/world/quest state, save slots, character/factory progress, high scores or achievements. These belong to `GameSave`, `GameStats` or `Achievements`.

An optional manifest `settings_schema` is cached with installed metadata and exposed as `GameSettings.schema` for future shared UI, Editor, CLI and VS Code tooling.

### Write results

Host `SettingsManager.setValue` and `remove` return the result of synchronizing QSettings. The `commitFailed` property describes the last write attempt. A later successful write clears the error. The Settings page shows a storage warning and restores rejected audio and animation controls. A volume drag commits on release.

Games can listen to `GameSettings.persistenceFailed()` for failed set, remove and clear operations. The facade suppresses `valueChanged` on storage errors. Keep the intended preference and retry after resolving the storage problem. The host does not queue automatic retries.
