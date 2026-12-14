# Mod SDK — rcc-v1 / host API 0.7 / app 0.7.3

Start with [Quickstart](../docs/sdk/QUICKSTART.md), [API index](../docs/sdk/OVERVIEW.md) and [generated signatures](../docs/sdk/API_REFERENCE.md).

- ExampleHelloMod 1.1.0 preserves legacy API/manifest behavior, including Audio calls.
- ExampleModernMod 1.1.0 targets API 0.7 / minimum app 0.7.3. It demonstrates lifecycle migration/save, keyboard/touch parity, host audio, optional haptics, local stats/achievements, live theme/language and scrollable short-screen layout.

```sh
python3 tools/sdk/build_package.py mod-sdk/ExampleModernMod --check
python3 tools/sdk/build_package.py mod-sdk/ExampleModernMod --rcc /path/to/Qt6/rcc --output build-sdk/example-modern.rcc
```

Run these commands from the repository root, or pass absolute paths. Example wrappers build from any working directory into their project's build/ folder and accept the rcc executable path. See Quickstart for Windows and standalone copied-project instructions. The helper creates an RCC plus SHA-256 sidecar; it does not publish/sign/grant trust. Use Qt 6 rcc; canonical mod internal prefix is `/`, mounted by the host at `qrc:/mods/<id>/`.

Every resource must appear in mod.qrc, including referenced icon, license and locale files. External games use Qt Quick and context services; they do not import the private LeoMiniGames module. Existing v0.5/v0.6 RCCs need no repacking just to run on 0.7.3. Manifest schema: [plugin-manifest](../schemas/plugin-manifest.schema.json).

With BUILD_TESTING=ON the main build compiles the examples and `ctest --test-dir build -R sdk_examples --output-on-failure` runs them offline in the real external engine. Manual Developer Lab import requires backend key verification and remains network-disabled. Physical device/codec/touch QA is still separate.

## Licensing

Package licensing is separate from developer trust/capability. The LeoMiniGames host/core is source-available under `LicenseRef-LMG-SAPEL-1.0`; this does not automatically license independent Publisher Package code.

Files explicitly carrying `LicenseRef-YoungLion-LMG-SDK-1.0` may be used under the dedicated SDK terms in `../licenses/YOUNGLION_LMG_SDK_LICENSE_1.0.txt`. Eligible proprietary Publisher Packages may use `LicenseRef-YoungLion-Publisher-Package-1.0` (`../licenses/YOUNGLION_PACKAGE_LICENSE_1.0.txt`) or another package license accepted by Platform policy.

Publishing through YoungLion is governed separately by `../docs/YOUNGLION_DEVELOPER_PUBLISHER_TERMS_1.0.md`. Native/L3 access additionally requires `../docs/NATIVE_L3_PUBLISHER_ADDENDUM_1.0.md`; a manifest or copyright license cannot self-grant Official/Verified/Native status.

### API version declarations

Omit version fields to use legacy defaults (target 0.6, minimum 0.5). Explicit API versions must be complete numeric 0.5/0.6/0.7 tokens, optionally with a patch component. The target cannot exceed host API 0.7, and the minimum cannot exceed the target. Empty, null, non-string, partial and suffixed declarations are rejected rather than silently treated as legacy.

### Save migration safety

Migration callbacks must return a plain map, advance the schema monotonically and never exceed the manifest's target save version. During a migration, nested loads, backup restores, slot creation/deletion and explicit or automatic commits are rejected. A failed migration leaves the original primary and backup intact; inspect `Save.lastError` and retry with a valid migration.

### Game locale lookup

Locale filenames are lowercase, underscore-separated language/script/region/variant names (for example `sr_latn_rs.json`). Lookup falls back from the exact supported tag to its core tag, script, region, historical Chinese `zh_tw`/`zh_cn` aliases, and base language, then the declared default and English. Invalid tags, private-use and extension subtags are not used in resource paths.

### Translation cache and diagnostics

Locale bundles are limited to 2 MiB per JSON file. The active game session retains at most 16 locale entries (including failed lookups) and 4 MiB of serialized-input accounting plus per-entry overhead, evicting least-recently-used entries. Switching language reuses the bounded cache; activating a game clears it. Malformed, oversized, unreadable and missing declared or selected bundles produce deduplicated `lmg.i18n` diagnostics; normal fallback remains available. The byte budget is not a measurement of exact process heap usage.

### Game settings quotas

Game settings writes are limited to 128-character keys, 64 KiB serialized values, 256 entries and 1 MiB of serialized key/value data per game. A rejected write leaves the old value unchanged. Existing oversized settings remain readable and removable; remove enough entries to resume writes. Legacy `Settings.setValue` writes to `games/<id>/settings/<key>` use the same key and quota checks as `GameSettings`. Host-wide settings are not subject to game quotas.

### Input source ownership

Existing `GameInput.press()`, `release()` and `setValue()` calls retain their legacy logical source. Physical keys are tracked independently. Host controls can use `setSourceValue(QObject*, action, value)` and `releaseSource(QObject*)` to isolate their contributions; destroying the source also clears its actions. The strongest absolute value wins (positive wins equal-magnitude ties); release is emitted only when the final contribution disappears. Zero and non-finite values release the calling source. Joystick disable, hide, remapping and destruction clear its own axes without clearing other controls; visual-only joystick mode does not inject actions.
