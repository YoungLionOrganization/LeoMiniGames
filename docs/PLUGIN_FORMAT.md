# RCC Plugin Format

## Compatibility contract

**The package format is still `rcc-v1`.** v0.7.3 does not introduce a second package format for normal mods.

Legacy minimum fields such as `id`, `name`, `version`, `entry` and optional `icon`/`icon_path` remain valid. New fields are additive and optional. A missing v0.6 field must not invalidate an otherwise valid legacy plugin.

The optional `min_app_version` field in a mod manifest or a mod or theme catalog row specifies the minimum launcher version. Omit the field when there is no minimum. If supplied, use a complete version string such as `0.7.3`. A launcher at `0.7.3-rc.2` precedes `0.7.3`. Build metadata does not affect precedence. An invalid minimum blocks the download. The separate QML API fields still accept their documented API tokens.

The mod and theme catalogs offer an update when both versions are valid and the catalog version has higher SemVer precedence. For example, neither `0.7.0-rc.1` nor `0.7.0+build.2` is an update to `0.7.0`. The installed mod card shows the installed version. The catalog card shows the available version. After an offline restart or a successful refresh that omits an installed mod, the installed card still offers Open and Remove. Reinstall and Update require the mod to appear in a successful catalog response during the current session.

Typical package:

```text
Main.qml
manifest.json
assets/icon.png
LICENSE                 # recommended/required by publishing policy
sfx/...
i18n/en.json            # optional
i18n/tr.json            # optional
```

Build with Qt `rcc -binary` and mount is still `qrc:/mods/<id>/`.

## Additive fields (0.6/0.7)

`license`, `license_file`, `source_url`, `source_available`, `locales`, `default_locale`, `tags`, `capabilities`, `save_version`, `settings_schema`, `plugin_level`, `orientation`.

The canonical machine-readable schema is `schemas/plugin-manifest.schema.json`. It intentionally permits additional fields for forwards compatibility.

Modern API 0.7 also uses api_version, min_api_version and required_capabilities; see [Manifest](sdk/MANIFEST.md). The shared [SDK builder](sdk/QUICKSTART.md) validates canonical resource inclusion and compiles with Qt 6 rcc. Missing API fields retain the legacy path.

## Security fields

A manifest may describe a requested `plugin_level`, but it cannot prove publisher verification, review, native trust or Level 3 authorization. RCC metadata is clamped to Level 1/2. Level 3 is established only by trusted catalog/client metadata and native trust policy.

Built-in and loaded native games reserve their IDs. A catalog RCC with a reserved ID cannot install or update. If a previously installed mod conflicts, close the game and use **Mods → Installed → Remove** to remove the RCC. The built-in or native game keeps its ID. Choose a distinct manifest and catalog ID before redistributing the mod.

## Resource budgets

The inspector checks file size before temporary registration. It then uses Qt resource metadata to check each file before reading the manifest or mounting the game. Invalid or unknown sizes fail validation.

| Scope | Maximum |
| --- | ---: |
| RCC file and total stored resource data | 64 MiB each |
| Total expanded resource data | 128 MiB |
| Each manifest.json | 1 MiB |
| Each QML, JS or MJS file | 4 MiB |
| Each other file | 32 MiB |
| Files | 10,000 |
| Directory levels per file | 32 |

These limits apply to installed games and Developer Lab imports. Count each exposed resource path, including aliases. Decoded image and audio memory depends on the media format and runtime.

## Publisher signature experiment (#68)

The current SDK emits a SHA-256 checksum. The launcher does not verify a detached publisher signature. Continue using the existing RCC format and installation checks. No signing key or extra field is required.

Run `python3 tests/test_publisher_signature.py` with OpenSSL 3 to exercise a proposed verification rule. This test uses synthetic bytes and temporary Ed25519 keys. It creates no production credentials and changes no package or catalog format.

The test signs the compact ASCII JSON array defined in `payload()`, with a fixed test domain, package format, publisher ID, key ID, game ID, exact version, byte count and lowercase SHA-256 digest in that order. The key ID is the lowercase SHA-256 of the DER SubjectPublicKeyInfo. The verifier checks the actual bytes and requires the publisher and key ID to match a separately supplied public key. Package content cannot enroll a key. The test permits two keys during rotation and rejects a revoked key even if its signature is valid.

Before any enforcement, the project owner must approve the trust source, enrollment process, signed key updates, revocation freshness and offline policy. A migration could start with reporting only, then require signatures for explicitly enrolled publishers on new installs and updates. Missing or invalid evidence under a mandatory policy must stop the candidate before replacement and preserve the previous package. Legacy installations retain their existing compatibility rules. A signature alone cannot authorize native code or establish publisher review.
