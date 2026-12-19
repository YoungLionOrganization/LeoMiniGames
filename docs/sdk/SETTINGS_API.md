# GameSettings and legacy Settings

GameSettings holds preferences under `games/<id>/settings/...`. Progress belongs in GameSave, scores in GameStats. Methods: `value(key[,fallback])`, `setValue(key,value)`, `contains`, `remove`, `clear`; properties: gameId/schema; signals: gameChanged/valueChanged(key,value).

Keys use letters/digits/underscore/dot/hyphen with optional slash-separated segments. Invalid keys do not escape the namespace. Missing or empty `settings_schema` selects legacy mode. Otherwise each key needs a rule. Existing flat declarations use version 1. Optionally include `"$schema": {"version": 1}` alongside the rules. Unknown versions reject writes.

Each game can store 256 keys of up to 128 characters each. A value may contain up to 8,192 nodes and 32 nesting levels. The serialized value limit is 64 KiB. The 1 MiB total includes serialized values and two bytes per key character. These limits measure settings data, not the size of a platform settings file.

A quota rejection emits `writeRejected` and leaves the previous value in place. Remove or shrink an entry and retry. A storage commit failure emits `persistenceFailed` instead. Neither outcome emits `valueChanged` for the rejected write.

Use `bool` or `boolean`, `string`, `enum` with a `values` array of strings, booleans or numbers, `integer` or `int`, and `number`. Numeric values must be finite and respect inclusive `minimum` and `maximum` (also `min` and `max`). A declared `default` must pass the same checks. A schema violation emits `writeRejected(key, reason)`, preserves storage and suppresses `valueChanged`. Reads retain the explicit fallback contract. Supply defaults in your game:

```qml
property int settingsRevision: 0
function difficulty() {
    let revision = settingsRevision
    return GameSettings.value("difficulty", "normal")
}
Connections { target: GameSettings; function onValueChanged(key, value) { settingsRevision += 1 } }
```

Method calls alone are not change-notifying QML properties. Connect valueChanged when the UI must update; `clear()` currently removes the namespace without per-key valueChanged, so refresh/reset your own view after a clear.

Legacy Settings.value/setValue/contains/remove remain scoped through the compatibility facade, including one-time migration of safe legacy keys. Its soundEnabled, soundVolume and animationsEnabled properties remain launcher preferences. They do not expose arbitrary host paths/credentials. Prefer GameAudio.setVolume for group audio settings.
