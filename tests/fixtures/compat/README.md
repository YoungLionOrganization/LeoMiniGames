# Backward-compatibility regression corpus

These source fixtures model the package/API surfaces that LeoMiniGames v0.5.x and v0.6.x exposed. `v0_5_canonical`, `v0_5_legacy_prefix`, and `v0_6_services` must remain accepted; `v0_7_modern` exercises explicit API negotiation; `malicious_legacy_namespace` must remain rejected because it escapes its `/mods/<id>` namespace.

The static validator runs without Qt. On a Qt-enabled build machine, `tools/build_compat_fixtures.sh` can compile the positive fixtures to RCC and runtime tests can mount them through `RccPackageInspector`.

The update candidates `unsupported_api`, `unsupported_minimum` and `unsupported_capability` share the installed `modern_v07_fixture` ID. The catalog operations test supplies each candidate with its actual size and SHA-256 so it reaches manifest validation. A rejected update must leave the installed index, RCC bytes, save schema and mounted entry intact.

## Registry collisions (roadmap 1.4)

The `registry_collision` test links the built-in XOX plugin and supplies two catalog rows. The synthetic `xox` row must report the collision before any download. The other row installs the real `v0_7_modern` fixture. Reloading plugins and removing that RCC must leave the built-in entry and its URL unchanged. The earlier reservation checks cover an ID claimed during a download and removal of an already installed conflict.
