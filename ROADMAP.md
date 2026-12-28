# LeoMiniGames — Granular Delivery Roadmap

Audit baseline: `e07797343fbfe91c5f2b07273da4039cb4020855` (2026-12-13). Architecture: [ARCHITECTURE.md](ARCHITECTURE.md). Existing release and specialized roadmaps retain their constraints. The 67 open GitHub issues at this audit are mapped below; an issue remains open until independently resolved.

## Rules for agents and maintainers

- Read [the shared architecture preamble](ARCHITECTURE.md#L1-L47) once per task/session, then the selected leaf, its ancestors, dependencies and relevant source/tests. Retrieve only the linked lines from the same revision; do not load the entire architecture for a narrow task.
- IDs are permanent. Add children without renumbering; a checked parent means every child is checked. `[x]` denotes the specific documented or directly visible baseline fact, not a fresh runtime test; `[ ]` means incomplete, unverified or planned. Every checked implementation leaf needs source, fixture/test, revision, environment and observed result.
- For partial work record evidence and add stable children; reopen contradicted claims. Reproduce each linked issue on current source before assuming the report still applies. Issue closure, CI, artifact build, real-device QA and production deployment are separate evidence.
- After architecture edits run `python3 tools/sync_roadmap_refs.py` and `python3 tools/sync_roadmap_refs.py --check`. Parent links cover only the parent text, not descendants. Never guess line numbers.
- Use [AGENTS.md](AGENTS.md), keep English Conventional Commits atomic/incremental, preserve license/compatibility, and do not publish releases or stores merely because documentation or CI is green.

## Proposed delivery order

| Gate | Briefs | Exit condition |
| --- | --- | --- |
| Current patch stability | 1–7, 12, 14, 21 | No known unmitigated critical data loss, trust escalation, startup or update regression; legacy fixtures and negative tests pass |
| Distribution qualification | 15–17 | Exact candidate matrix, package integrity, clean-client servicing and disclosed physical/device/live-service gaps |
| Quality and content | 8–11, 13 | Theme/input/audio/i18n and SDK regressions tested; measured performance; game content quality |
| v0.8 and later | 4.5, 18–20 | Approved feature contracts and compatibility, Save Transfer, optional containers/visual assets and creator roadmap; no implied release commitment |

Cross-dependencies: 2 precedes 7 and signed package decisions; 3 precedes session-scoped 4/6/9/10/12; 5 precedes theme/native package transactions; 14/15 precede 16 publication; 17 is required for live-service evidence; 21 applies throughout. Prioritize P0 issue labels within each group. Preserve specialized roadmaps and existing release gates.

## Verification plan

### 1. Catalog compatibility and registry (P0)

- [ ] 1.0 Catalog compatibility and registry — [Architecture L48–L52](ARCHITECTURE.md#L48-L52)
  - [x] 1.1 Load a supported API 0.7 fixture — [Architecture L54–L58](ARCHITECTURE.md#L54-L58)
    - At 46e63abb8811c6cfe3366c646110065a01e2536a on Debian 13 x86_64, Qt 6.8.2 offscreen and GCC, a direct build of tests/test_external_session.cpp passed 908 assertions with the RCC fixtures. tests/fixtures/compat/v0_7_modern selected qrc:/mods/modern_v07_fixture/Main.qml and exposed API 0.7 and all five required capabilities through src/core/GameRuntime.cpp. Substituting an unsupported requirement in a temporary fixture failed the capability check. On Ubuntu 24.04 x86_64 with Qt 6.10.2 at e00cfd078d3900bb5059dc31f75647f4c41100e1, [CTest](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50508506394/job/155851643127) passed installed_api07_session and external_engine_session (45/45 overall). The launcher opened and closed v0_7_modern offscreen.
  - [x] 1.2 Reject an incompatible fixture without displacing the installed version — [Architecture L60–L64](ARCHITECTURE.md#L60-L64)
    - At 379ff14e2b51770baa0d5331289bd39fad7d2d57, a direct GCC build of tests/test_catalog_operations.cpp on Debian 13 x86_64 with Qt 6.8.2 passed 85 assertions. src/core/ModManager.cpp rejected the unsupported_api, unsupported_minimum and unsupported_capability RCC fixtures after download. The previous package and index stayed byte-identical, save schema 1 remained selected and the mounted Main.qml was still readable.
    - At `534937a7de69f66ad6d4b87eca0e9bc53931539a` with GCC and Qt 6.8.2 offscreen on Debian 13 x86_64, tests/test_catalog_operations.cpp opened the retained v0_7_modern entry through src/core/ExternalGameRuntime.cpp after each of the three rejections. Three direct runs with QML_DISABLE_DISK_CACHE=1 and QT_FATAL_WARNINGS=1 passed 107 assertions each plus all three asynchronous launches. A temporary build without GameRuntime failed at QML startup as expected. This exercises the installed entry directly, without launcher navigation.
  - [x] 1.3 Preserve rcc-v1 and additive manifests — [Architecture L66–L68](ARCHITECTURE.md#L66-L68)
    - [x] 1.3.1 Document the rcc-v1 compatibility contract — baseline: docs/PLUGIN_FORMAT.md documents the contract — [Architecture L70–L74](ARCHITECTURE.md#L70-L74)
    - [x] 1.3.2 Verify preserve rcc-v1 and additive manifests against current source — [Architecture L76–L78](ARCHITECTURE.md#L76-L78)
      - At 1aabd75e0a70deaf0a06ff5d74cec1b13f99f52f, direct GCC builds on Debian 13 x86_64 with Qt 6.8.2 passed tests/test_rcc_compat.cpp for v0.5 canonical and prefixed packages and v0.6 services without API declarations. tests/test_mod_recovery.cpp reproduced missing labels before the fix in src/core/ModManager.cpp. The v0_6_services name and icon now survive sparse refresh, offline restart and index recovery. Explicit catalog labels still take precedence. At 97f827cc4fbaa71d62fdc1c362aae9bd1ada0828 on the same local setup, rcc_compat and mod_recovery passed again, and catalog_operations passed 107 assertions. The [Ubuntu launcher run](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50508506394/job/155851643127) at e00cfd078d3900bb5059dc31f75647f4c41100e1 also passed installed_rcc_session with v0_6_services, rcc_backward_compat and mod_recovery.
  - [x] 1.4 Prevent registry ID collisions — `2ea2646dda0807f7286978daf46c674f4cfaa3dd` · Debian 13 x86_64, Qt 6.8.2, GCC · src/core/GameRegistry.cpp, src/core/ModManager.cpp and qml/ModCard.qml. Direct build of tests/test_registry_collision.cpp (`/tmp/conflictNow /tmp/r35/fixture.rcc`, v0_7_modern and static XOX) passed reservation, release, late conflict, removal and registry reload. A temporary offscreen Qt Quick probe confirmed conflicting cards disable open/update while retaining removal and in-flight cancellation. — [#35](https://github.com/YoungLionOrganization/LeoMiniGames/issues/35) — [Architecture L81–L87](ARCHITECTURE.md#L81-L87)
  - [x] 1.5 Consume bounded catalog pagination — `667661ca8cfe6dcefee4e97787bce1ceea908521` · Debian 13 / Qt 6.8.2 · src/core/CatalogPages.h · tests/test_catalog_pages.cpp · direct g++ build and /tmp/r33/test passed 101-item mod and theme catalogs, cancellation, overlaps and failed pages. — [#33](https://github.com/YoungLionOrganization/LeoMiniGames/issues/33) — [Architecture L89–L95](ARCHITECTURE.md#L89-L95)
    - At `3c693556db1493405d1a1a815d6d1913c9d11d0c` on Debian 13 x86_64 with GCC and Qt 6.8.2, a direct build of tests/test_catalog_pages.cpp passed for ModManager and ThemeCatalogManager. Cancelling from loadingChanged previously left the first request active. Both models now reject its late reply during retry. CatalogPages preserved provider order through 20 pages and 2,000 entries, rejected a declared 2,001 and retained the full snapshot. FakeNetwork fixtures only.
  - [x] 1.6 Separate installed and remote metadata — [Architecture L97–L101](ARCHITECTURE.md#L97-L101)
    - At `aeb9e9d39991407655e91ab752e5a3c8a8bed8ef`, src/core/ModManager.cpp keeps delisted and offline installs playable without advertising stale downloads. Debian 13 x86_64, GCC, Qt 6.8.2. Direct builds of tests/test_library_refresh.cpp and tests/test_mod_recovery.cpp (/tmp/delistedBuild/test with compatibility fixtures) passed delisting, relisting, restart, digest mismatch and installed identity checks. tests/test_installed_publisher.cpp passed the offline publisher check. tests/test_catalog_operations.cpp passed 107 checks including reopening after a rejected update. An offscreen ModCard probe confirmed removal and launch stay visible.
    - Partial evidence at ce41d4c6a21293241ab5da19b5b46c2580be0a4e on Debian 13 x86_64, Qt 6.8.2 and GCC. A direct build of tests/test_mod_recovery.cpp reproduced a stale installed version on offline restart. src/core/ModManager.cpp now restores the mounted v0_7_modern version, entry and save schema despite a conflicting index and subsequent 0.9.0 catalog row. The update remains visible separately. Catalog operations passed 51 assertions. Installed publisher provenance remains a separate requirement under 2.1 and 2.2.
  - [ ] 1.7 Centralize SemVer and capability negotiation — [Architecture L103–L107](ARCHITECTURE.md#L103-L107)
    - At 481ada74f0a8374c639a04665bfbd510f114842f on Debian 13 x86_64 with GCC and Qt 6.8.2, tests/test_catalog_operations.cpp first reproduced a download with an invalid minimum. Direct builds passed 73 catalog/update and 61 theme package assertions after sharing src/core/PackageCompatibility.h and src/core/SemVer.h across both catalogs. Missing optional minima remain accepted. Malformed minima fail before download, and prerelease and build metadata ordering is covered in tests/test_theme_package.cpp. Platform CI pending.
    - At `5044875540046803dadff7b780e3e3ab53a7b9d5` on Debian 13 x86_64 with GCC and Qt 6.8.2, direct builds of tests/test_mod_recovery.cpp, tests/test_catalog_operations.cpp (107 assertions) and tests/test_theme_package.cpp (61 assertions) passed. ModManager and ThemeCatalogManager share PackageCompatibility::isNewerVersion. A 0.7.0 install rejected lower, equivalent and malformed update labels, offered 0.10.0 and cleared the offer on catalog removal. qmlcachegen compiled ModCard.qml and ModsPage.qml. Device rendering remains unverified.
  - [ ] 1.8 Refresh library without restart — [Architecture L109–L113](ARCHITECTURE.md#L109-L113)
    - Model evidence at 1a3307879af5d97a0252b83cb88bdaf2d8814243 on Debian 13 x86_64 with Qt 6.8.2 and GCC. A direct build of tests/test_library_refresh.cpp reproduced selection loss when a second RCC was installed. src/core/GameRegistry.cpp now preserves surviving rows by ID. With v0_7_modern and v0_6_services the selection, query, failed update, reinstall, reorder and removal checks passed twice, including QT_FATAL_WARNINGS=1. tests/test_registry_collision.cpp passed. Visual focus and device checks remain open.

### 2. Installed trust and provenance (P0)

- [ ] 2.0 Installed trust and provenance — [Architecture L115–L119](ARCHITECTURE.md#L115-L119)
  - [x] 2.1 Reopen trusted installation and compare saved provenance — [Architecture L121–L125](ARCHITECTURE.md#L121-L125)
    - At 4e1c2f7db669ddafef7710fab54fda07200073d0 on Debian 13 x86_64 with GCC and Qt 6.8.2, a direct build of tests/test_installed_publisher.cpp installed v0_7_modern with a simulated catalog and reopened it in a fresh process. src/core/ModManager.cpp retained the package ID, digest, version, publisher, review and level. Offline startup and legacy indexes without evidence did not grant a badge. This records catalog claims only. Signatures and live provider checks remain open.
    - At `a9f5c565115606f183f89b4fcdee30ae91fc9e23` on Debian 13 x86_64, a direct GCC and Qt 6.8.2 build of tests/test_installed_publisher.cpp with v0_7_modern.rcc passed install, fresh-process restart and legacy index cases. The library reopened version 0.7.0 and Main.qml offline at level 1. The stored review and level 2 remained separate from the current badge.
  - [x] 2.2 Prevent mutable catalog labels from elevating installed trust — [Architecture L127–L131](ARCHITECTURE.md#L127-L131)
    - The same fixture at 4e1c2f7db669ddafef7710fab54fda07200073d0 reproduced a verified library badge after a catalog digest change. src/core/GameRegistry.cpp now requires matching installation evidence and a current catalog decision. The Linux Qt 6.8.2 test passed changed digest, version, review, publisher and official label cases while retaining the separate catalog result. The original installed_publisher test passed on [Ubuntu](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50508506394/job/155851643127), [Windows](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50508506394/job/155851643111) and [macOS](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50508506394/job/155851643272) at e00cfd078d3900bb5059dc31f75647f4c41100e1.
    - At `a9f5c565115606f183f89b4fcdee30ae91fc9e23` the same local test also checked the persisted publisher, identity, digest, level and review after every refresh, including a level-only change. A temporary build expecting a different publisher name failed the comparison.
  - [ ] 2.3 Verify independent publisher signatures — [#68](https://github.com/YoungLionOrganization/LeoMiniGames/issues/68) — [Architecture L133–L139](ARCHITECTURE.md#L133-L139)
    - Test-only evidence at 66807c8f771ec8f3d2e3850991048396fbbe701c on Debian 13 x86_64 with OpenSSL 3.5.7. python3 tests/test_publisher_signature.py passed eight synthetic checks for canonical bytes, valid and invalid signatures, digest and size mismatches, metadata changes, unknown publishers, rotation and revocation. docs/PLUGIN_FORMAT.md describes the experiment. Production key policy, runtime verification and migration remain open.
  - [ ] 2.4 Separate compatibility, authenticity, and review — [Architecture L141–L145](ARCHITECTURE.md#L141-L145)
  - [ ] 2.5 Freeze authorization and revocation semantics — [Architecture L147–L151](ARCHITECTURE.md#L147-L151)

### 3. Session recovery and lifecycle (P0)

- [ ] 3.0 Session recovery and lifecycle — [Architecture L153–L157](ARCHITECTURE.md#L153-L157)
  - [x] 3.1 Resume built-in session after a cold start — [Architecture L159–L163](ARCHITECTURE.md#L159-L163)
    - Linux x86_64 at 349dd9b2829eafae902416a40eb438906583cbcb, GCC and Qt 6.8.2 offscreen. Direct build of tests/test_builtin_persistence.cpp (builtin_state_persistence), run as QT_QPA_PLATFORM=offscreen /tmp/test31, passed 112 parent assertions in each of 20 runs. A child process checkpointed all six games through src/core/GameLifecycle.cpp and src/core/GameSave.cpp. After exit, a separate reader compared restored states with pre-save snapshots. An empty reader profile failed comparison as expected. Mobile lifecycle and device restarts remain unverified.
    - At `99962b1f5b003ef8aec11e008e932f1b57e6120a` on Debian 13 x86_64, GCC and Qt 6.8.2 offscreen, a clean direct build of tests/test_builtin_persistence.cpp passed 116 assertions, including the six-game process restart. Three repeats also passed. plugins/builtin/ReactionTap/ReactionTapGame.cpp previously accepted a one-round total of 211 ms with a last time of 210 ms. The test now checks rejection without state changes and the exact prior-round limit. No device lifecycle claim.
  - [x] 3.2 Open a damaged save without harming other games — [Architecture L165–L169](ARCHITECTURE.md#L165-L169)
    - 0646528a3f3e9118f8c13d9bd62a265d9964b371 · Linux x86_64, GCC and Qt 6.8.2 · direct build of tests/test_save_safety.cpp with src/core/GameSave.cpp and AppPaths.cpp, /tmp/test_save passed 340 assertions. Independent payload, header-length and backup damage selected the surviving copy. With both copies invalid, forceSave refused to overwrite either file and the same service could load, update and reopen another game. Both damaged files remained byte-identical. Local filesystem evidence only.
  - [ ] 3.3 Scope SDK ownership to the session generation — [#57](https://github.com/YoungLionOrganization/LeoMiniGames/issues/57) — [Architecture L171–L177](ARCHITECTURE.md#L171-L177)
    - Partial evidence at 42527f3826772571c4a534350726d40645d15f3d on Linux x86_64, GCC, Qt 6.8.2 offscreen with software rendering. src/core/ExternalGameRuntime.cpp binds external services per engine and revokes them on unload. Before the fix, delayed calls closed the next game, modified settings, saves, input, audio, progress, timing, language, display and diagnostics, and requested vibration.
    - Direct builds of tests/test_external_session.cpp passed 881 assertions across RCC fixtures, both on this revision and combined with #137 at 717ead1. tests/test_sdk_examples.cpp passed 61 assertions with ExampleHelloMod, ExampleModernMod and ExampleTheme built by tools/sdk/build_package.py. The SDK test caught a missing live settings notification, fixed in src/core/GameSettingsSession.h.
    - Supporting checks passed in tests/test_app_session.cpp (including a save veto), tests/test_settings_quota.cpp, tests/test_input_reentrancy.cpp (24), tests/test_save_safety.cpp (322) and tests/test_game_services.cpp (112). Haptics used an injected output. Physical playback, device input, vibration and full CI remain separate verification steps.
    - 83ee534ba3b217c9a907a818458df682769091af integrated #137 (56fb0f5) with the SDK changes. Linux x86_64 GCC and Qt 6.8.2 offscreen passed 898 assertions on three runs of tests/test_external_session.cpp. An HTTPS request to a loopback listener was cancelled exactly once, its callback could not clear settings, and permissions stayed separate across three engines. No TLS handshake or external service was required.
  - [ ] 3.4 Define session teardown ordering — [Architecture L179–L183](ARCHITECTURE.md#L179-L183)
    - Session teardown at `b3a286436e043d61ee34ef3ef971aa13bfc59c07` · src/core/GameStats.cpp preserves newer activations from both commit and failure callbacks. Debian 13 x86_64, GCC, Qt 6.8.2 offscreen, direct build of tests/test_game_services.cpp (/tmp/statsSwitchTest) passed 116 checks × 4 including counter ownership after reopening.
    - Partial clock evidence at e4c8743ee220c1c8832ae63f068471dee2939b0d · src/main.cpp binds src/core/GameClock.cpp to the lifecycle before facade callbacks. With the previous bindings, both close and direct unload left elapsed time advancing. On Linux x86_64, GCC with Qt 6.8.2, a direct build of tests/test_lifecycle_reentrancy.cpp (/tmp/clock34/test) passed 49 checks including immediate replacement from unload. Host syntax check passed. Combined device teardown remains unverified.
  - [ ] 3.5 Handle suspend, resume and background — [Architecture L185–L189](ARCHITECTURE.md#L185-L189)
    - Partial host evidence at f1bdd4c5d6e1741a8ab437d38ad815193b89781c · src/main.cpp and src/core/GameLifecycle.cpp guard the active generation across pause, background, checkpoint, foreground and resume. Before the fix three replacement cases failed, including reopening the same game ID. Linux x86_64, GCC and Qt 6.8.2, direct build of tests/test_lifecycle_reentrancy.cpp (/tmp/background35/test) passed all 52 assertions. Host syntax check passed. Physical interruption, minimize and Android recreation remain unverified.
  - [x] 3.6 Keep lifecycle reentrancy regression fixtures — [Architecture L191–L195](ARCHITECTURE.md#L191-L195)
    - Partial evidence at e65e053ffbe1c14410776f00904e8c434e8f6dcc · src/core/GameLifecycle.cpp guards the save hook, notification and commit per generation. Four checks failed before the fix, including a partially written autosave. Linux x86_64 GCC with Qt 6.8.2, direct build of tests/test_lifecycle_reentrancy.cpp (/tmp/recursive36/test) passed 54 checks. Rebuilt with the tests/test_builtin_persistence.cpp fixture from ecc2f2a, /tmp/recursive36/cold passed 112 checks.
    - d1550a5d82a503e50ab9d54c79bbfca193454591 · Same host and build command, /tmp/recursive36/test passed 59 checks. The save hook schedules deletion of the retired game, installs a replacement and drains the deferred delete. QPointer cleared, the old save emitted no stale request, the replacement committed once and repeated unload did not duplicate notifications.

### 4. Save, settings and durable storage (P0)

- [ ] 4.0 Save, settings and durable storage — [Architecture L197–L201](ARCHITECTURE.md#L197-L201)
  - [x] 4.1 Preserve LMGSAVE framing and backup contract — [Architecture L203–L205](ARCHITECTURE.md#L203-L205)
    - [x] 4.1.1 Document LMGSAVE framing and atomic backup behavior — baseline: docs/SAVE_SYSTEM.md describes framing and atomic backup — [Architecture L207–L211](ARCHITECTURE.md#L207-L211)
    - [x] 4.1.2 Verify LMGSAVE framing and backup compatibility — [Architecture L213–L215](ARCHITECTURE.md#L213-L215)
      - 240f563fbc7fed1661d3379c817389f213305457 · Linux x86_64, GCC and Qt 6.8.2 · Built the v0.7.0 writer (f340c22db5bab6b6a3a99d58b891294adec5d15a) with legacy_fixture, schema 1, coins 17 and level forest. Direct build of tests/test_save_safety.cpp with src/core/GameSave.cpp and AppPaths.cpp (/tmp/test_save) passed 332 assertions. Read the original bytes, decoded current framing and checked SHA-256 independently, then verified exact backup rotation and restoration. Combined with #153 at e45671f, 350 checks passed.
  - [ ] 4.2 Confine portable save slot identity — [#82](https://github.com/YoungLionOrganization/LeoMiniGames/issues/82) — [Architecture L218–L224](ARCHITECTURE.md#L218-L224)
  - [ ] 4.3 Enforce aggregate save quotas — `81ee3e9d230038a8d7f1807de884c1fb3ac8d127` · Debian 13 / Qt 6.8.2 · src/core/GameSave.cpp · tests/test_save_safety.cpp (direct g++ build, /tmp/test_save) passed 285 assertions × 5 including competing writers. At `c9659ba8e52e3488ff586c21c701e1f396680cb6`, tests/test_save_safety.cpp (direct g++ build, /tmp/quotaRetry/test, Debian 13 x86_64, Qt 6.8.2) passed 390 assertions × 4 including exact restore budget, one byte short, checkpoint retry and retained protection. — [#78](https://github.com/YoungLionOrganization/LeoMiniGames/issues/78) — [Architecture L226–L232](ARCHITECTURE.md#L226-L232)
  - [x] 4.4 Bound in-memory value complexity — [#79](https://github.com/YoungLionOrganization/LeoMiniGames/issues/79) — [Architecture L234–L240](ARCHITECTURE.md#L234-L240)
    - b9a224c8e09fc729198d15924659863a5331852f · src/core/GameSave.cpp and tests/test_save_safety.cpp · Linux x86_64 GCC and Qt 6.8.2, direct build /tmp/depth44/test passed 357 assertions three times. A valid depth-64 list and a 100,000-node value failed identity migration before the fix. Both now round-trip at their limits. One additional level or node is rejected without overwriting the original. The suite also checks key/string sizes and aggregate CBOR cost.
  - [ ] 4.5 Deliver user-controlled backup and restore — [#81](https://github.com/YoungLionOrganization/LeoMiniGames/issues/81) — [Architecture L242–L248](ARCHITECTURE.md#L242-L248)
  - [x] 4.6 Validate migrations before committing — [Architecture L250–L254](ARCHITECTURE.md#L250-L254)
    - b9a224c8e09fc729198d15924659863a5331852f · src/core/GameSave.cpp and tests/test_save_safety.cpp · Linux x86_64 GCC and Qt 6.8.2, direct build /tmp/depth44/test passed 357 assertions three times. Two-step primary and backup migrations preserved memory and original bytes after missing, throwing or invalid second steps. Retry applied each transform in order. Untouched lists and byte arrays retain their types, including after writing and reloading.
  - [x] 4.7 Enforce settings schema at write time — `47496795e535d00926395e04d025ef5853192641` · Debian 13, Qt 6.8.2, g++ · src/core/GameSettings.cpp · /tmp/settings_schema from tests/test_settings_schema.cpp passed rejection, reopen and compatibility checks. — [#42](https://github.com/YoungLionOrganization/LeoMiniGames/issues/42) — [Architecture L256–L262](ARCHITECTURE.md#L256-L262)
    - 0bfdb5ca7fe98c5406d358b463cc43a7867e1d83 · src/core/GameSettings.cpp compared nested enum members using coercive QVariant equality. Replacing a numeric choice with a string for the same ID failed before the fix. Linux x86_64 GCC and Qt 6.8.2, direct builds of tests/test_settings_schema.cpp, test_settings_quota.cpp and test_settings_commit.cpp (/tmp/q47test/schema, quota, commit) passed type, version, default, range, reopen, quota and retry checks. Identical reactivation emitted no duplicate notification.
  - [x] 4.8 Bound per-game settings storage — [#43](https://github.com/YoungLionOrganization/LeoMiniGames/issues/43) — [Architecture L264–L270](ARCHITECTURE.md#L264-L270)
    - 25a987bd5634214d60ac9e20ab5360f0fedc32ab · src/core/GameSettings.cpp and tests/test_settings_quota.cpp · Linux x86_64 GCC and Qt 6.8.2, direct build /tmp/q48test/quota passed key length, count, nested values, aggregate byte rejection, separate-file reopen, oversized legacy value repair, isolation and capacity reuse. Also passed linked with #159 at cebb168. The schema and commit/retry tests passed on the same host.
  - [ ] 4.9 Report durable settings commit failures — [#44](https://github.com/YoungLionOrganization/LeoMiniGames/issues/44) — [Architecture L272–L278](ARCHITECTURE.md#L272-L278)
    - Partial evidence at 007e7a67eb8bf3fd619919a374d9af878012a780 · src/core/GameSettings.cpp previously sent a retired write's outcome to the session activated from commitStatusChanged. Linux x86_64, GCC and Qt 6.8.2, direct tests/test_settings_commit.cpp build (/tmp/commit49) passed blocked write, remove, clear, file-size fault, retry and replacement notification checks. Settings schema and quota tests also passed. Interactive UI retry remains unverified.
  - [ ] 4.10 Report statistics and achievement durability — `21d697f76568b892071fc7541eef6c8cf3d7c0da` · Debian 13 / Qt 6.8.2 · src/core/{GameStats,Achievements}.cpp · direct g++ build of tests/test_game_services.cpp (offscreen) passed 54 assertions with open and flush failures. At `57e2239914befbc620ac3ed006e039ca1e2463f4`, tests/test_game_services.cpp (direct g++ build, /tmp/activationBin, Debian 13 x86_64, Qt 6.8.2 offscreen) passed 115 assertions × 4 including reactivation during an unlock. — [#24](https://github.com/YoungLionOrganization/LeoMiniGames/issues/24) — [Architecture L280–L286](ARCHITECTURE.md#L280-L286)
  - [ ] 4.11 Validate lock, disk full and crash recovery — [Architecture L288–L292](ARCHITECTURE.md#L288-L292)
    - Partial evidence at 33cbe28317d4a87faa983d56b8a13ed2f113ea9a · Linux x86_64 GCC and Qt 6.8.2 · tests/test_storage_lock.cpp linked with src/core/StorageLock.cpp, GameSave.cpp and AppPaths.cpp (/tmp/test411) passed five runs. A child exited with an uncommitted QSaveFile and a held lock. The next owner recovered the profile, excluded a competing writer and reopened both committed scores. Child-only RLIMIT_FSIZE faults during backup and primary writes preserved the expected bytes, then retry and restore succeeded. Other platforms and every rename boundary remain unverified.
  - [ ] 4.12 Separate saves, settings and credentials — [Architecture L294–L298](ARCHITECTURE.md#L294-L298)
    - Partial evidence · Preserve local diagnostic reports on failed replacement — `428cb1077369dd170d6f7795d91d89a75e701987` · src/core/PluginDiagnostics.cpp · Debian 13 / Qt 6.8.2 · direct g++ build of tests/test_runtime_platform.cpp (offscreen) passed. A zero file size limit preserved both reports. Retry exported only the active session. Android providers unverified.

### 5. Package installation and RCC safety (P0)

- [ ] 5.0 Package installation and RCC safety — [Architecture L300–L304](ARCHITECTURE.md#L300-L304)
  - [ ] 5.1 Recover corrupt or missing installed index — `3ff4f146d1b85102b5757274d5da9daa24e09a62` · Debian 13, Qt 6.8.2 · `src/core/ModManager.cpp`, `tests/test_mod_recovery.cpp` · direct g++ build, `/tmp/r26/test /tmp/r35` passed, two offline packages recovered after missing, malformed and oversized index. CI pending — [#26](https://github.com/YoungLionOrganization/LeoMiniGames/issues/26) — [Architecture L306–L312](ARCHITECTURE.md#L306-L312)
  - [ ] 5.2 Recover interrupted same-version reinstall — `3ff4f146d1b85102b5757274d5da9daa24e09a62` · Debian 13, Qt 6.8.2 · `src/core/ModManager.cpp`, `tests/test_mod_recovery.cpp` · direct g++ build, `/tmp/r26/test /tmp/r35` passed, restart snapshots before and after index commit selected the expected generation and rejected a digest mismatch. CI pending — [#27](https://github.com/YoungLionOrganization/LeoMiniGames/issues/27) — [Architecture L314–L320](ARCHITECTURE.md#L314-L320)
  - [ ] 5.3 Limit RCC expanded resource bytes — `faa3cd5221e3168f83040e257e7ef5261befb2dc` · Debian 13 / Qt 6.8.2 · src/core/RccPackageInspector.cpp · tests/test_rcc_budget.cpp · direct g++ build, /tmp/budget62 /tmp/qt/usr/lib/qt6/libexec/rcc and /tmp/compat62 /tmp/r35 passed compressed fixture budgets and v0.5–v0.7 compatibility. CI pending — [#62](https://github.com/YoungLionOrganization/LeoMiniGames/issues/62) — [Architecture L322–L328](ARCHITECTURE.md#L322-L328)
  - [ ] 5.4 Fuzz RCC and manifest inspection — [#63](https://github.com/YoungLionOrganization/LeoMiniGames/issues/63) — [Architecture L330–L336](ARCHITECTURE.md#L330-L336)
  - [ ] 5.5 Preserve previous RCC import on validation failure — `b2a8a55aaacb7d19815ab799cafbccae96ec91f6` · Debian 13 / Qt 6.8.2 · `src/core/DeveloperManager.cpp`, `tests/test_developer_import.cpp` · direct g++ build, `/tmp/d29/test /tmp/r35/fixture.rcc` (v0_7_modern), malformed replacement and close veto preserved launch. CI pending — [#64](https://github.com/YoungLionOrganization/LeoMiniGames/issues/64) — [Architecture L338–L344](ARCHITECTURE.md#L338-L344)
  - [ ] 5.6 Cancel package downloads — `eda34d439768e1ea7cbf71b59792ea172997fe15` · Debian 13 / Qt 6.8.2, direct g++ build of tests/test_mod_cancel.cpp and /tmp/r65/test /tmp/r65/fixture.rcc passed ticket, partial and final chunk cancellation, late replies and retry for ModManager. ModCard and ModsPage compiled with qmlcachegen. Device interaction and CI pending — [#65](https://github.com/YoungLionOrganization/LeoMiniGames/issues/65) — [Architecture L346–L352](ARCHITECTURE.md#L346-L352)
  - [ ] 5.7 Bound aggregate download resources — `fdebec9b29366e0bc6685633fb64a7e1413223df` · Debian 13 / Qt 6.8.2, direct g++ build of tests/test_download_budget.cpp passed simulated FIFO, aggregate bytes, parallel transfers, cancellation, failure and owner release in src/core/PackageDownloadQueue.h. Live transfers pending — [#66](https://github.com/YoungLionOrganization/LeoMiniGames/issues/66) — [Architecture L354–L360](ARCHITECTURE.md#L354-L360)
  - [ ] 5.8 Constrain package redirects — [#67](https://github.com/YoungLionOrganization/LeoMiniGames/issues/67) — [Architecture L362–L368](ARCHITECTURE.md#L362-L368)
    - Evidence from `ae175be375b51ba219a26d9928f5076fdf2a5c78` · Debian 13 / Qt 6.8.2, direct g++ build of tests/test_catalog_operations.cpp, with the local test fixture passed 51 assertions including fake CDN redirects, loops and URL redaction in src/core/NetworkSafety.h and both catalogs. Live CDN and DNS resolution unverified.
  - [ ] 5.9 Bind tickets to catalog identity — [Architecture L370–L374](ARCHITECTURE.md#L370-L374)
  - [ ] 5.10 Validate mount namespace and removal — [Architecture L376–L380](ARCHITECTURE.md#L376-L380)
  - [ ] 5.11 Document install/reinstall/remove state machine — [Architecture L382–L386](ARCHITECTURE.md#L382-L386)

### 6. Runtime isolation and SDK execution (P0)

- [ ] 6.0 Runtime isolation and SDK execution — [Architecture L388–L392](ARCHITECTURE.md#L388-L392)
  - [ ] 6.1 Document and enforce L1/L2/L3 capability boundaries — [Architecture L394–L396](ARCHITECTURE.md#L394-L396)
    - [x] 6.1.1 Document L1/L2/L3 levels and RCC authority limits — baseline: docs/PLUGIN_LEVELS.md and docs/PLUGIN_FORMAT.md define levels — [Architecture L398–L402](ARCHITECTURE.md#L398-L402)
    - [ ] 6.1.2 Verify document and enforce L1/L2/L3 capability boundaries against current source — [Architecture L404–L406](ARCHITECTURE.md#L404-L406)
  - [ ] 6.2 Define enforceable external QML isolation — [#58](https://github.com/YoungLionOrganization/LeoMiniGames/issues/58) — [Architecture L409–L415](ARCHITECTURE.md#L409-L415)
  - [ ] 6.3 Scope external network permissions — [#59](https://github.com/YoungLionOrganization/LeoMiniGames/issues/59) — [Architecture L417–L423](ARCHITECTURE.md#L417-L423)
  - [ ] 6.4 Bound game network resources — [#60](https://github.com/YoungLionOrganization/LeoMiniGames/issues/60) — [Architecture L425–L431](ARCHITECTURE.md#L425-L431)
    - Evidence from e12c06c50f4c8b91bf6032b22fba979f60047990 on Linux x86_64 with Qt 6.8.2. Direct GCC AddressSanitizer builds of tests/test_game_network.cpp with src/core/GameNetworkBudget.cpp passed loopback transfer, deadline, redirect, budget and cancellation checks on three runs. src/core/ExternalGameRuntime.cpp passed syntax validation. Full QML engine, HTTPS and device CI pending.
  - [ ] 6.5 Bound external component startup — [#61](https://github.com/YoungLionOrganization/LeoMiniGames/issues/61) — [Architecture L433–L439](ARCHITECTURE.md#L433-L439)
    - Partial evidence at 5e7ae4ae2875858729fe1bd7c1f3d1f2521aeb48. src/core/ExternalGameRuntime.cpp prepares QML asynchronously for qml/GameHost.qml with a ten-second preparation deadline. On Linux x86_64 with GCC and Qt 6.8.2, direct builds of tests/test_external_startup.cpp with QT_QPA_PLATFORM=offscreen, QT_QUICK_BACKEND=software and QML_DISABLE_DISK_CACHE=1 passed cancellation, timeout, invalid component and recovery checks in three runs. The 2,500-delegate fixture took 67.7–82.3 ms on first synchronous load and 30.9–49.8 ms on repeat. The asynchronous call returned in 1.8–2.4 ms and reached ready in 29.2–62.5 ms. These are local observations, not frame deadlines.
    - tests/test_external_session.cpp passed 898 assertions. tests/test_sdk_examples.cpp passed 61 assertions in each mode with and without --async. This baseline still used synchronous root creation.
    - Partial evidence at a0b1de85dea167077f245631ebbd5ac78f05ebd6. src/core/ExternalGameRuntime.cpp now uses cooperative Qt incubation. With the same Linux fixture and QT_FATAL_WARNINGS=1, three direct runs of tests/test_external_startup.cpp passed cancellation during construction, immediate shutdown after unload and recovery. First synchronous loads took 38.1–66.5 ms and repeat loads 27.7–31.7 ms. Async calls returned in 1.3–1.5 ms and reached ready in 46.0–48.8 ms. Maximum gaps between event loop samples were 2.2–2.5 ms. The direct session and SDK tests again passed 898 and 61 assertions per SDK mode respectively. Individual handlers can still block. CI and physical-device measurements remain open.
  - [ ] 6.6 Define deterministic simulation services — [Architecture L441–L445](ARCHITECTURE.md#L441-L445)
  - [ ] 6.7 Maintain legacy and modern compatibility adapters — [Architecture L447–L451](ARCHITECTURE.md#L447-L451)
  - [ ] 6.8 Version public SDK service contracts — [Architecture L453–L457](ARCHITECTURE.md#L453-L457)
  - [ ] 6.9 Design process-isolated runtime migration — [Architecture L459–L463](ARCHITECTURE.md#L459-L463)

### 7. Trusted native plugin ABI (P0)

- [ ] 7.0 Trusted native plugin ABI — [Architecture L465–L469](ARCHITECTURE.md#L465-L469)
  - [ ] 7.1 Keep native ABI separate from QML API — [Architecture L471–L473](ARCHITECTURE.md#L471-L473)
    - [x] 7.1.1 Document distinct native and QML API versions — baseline: docs/TRUSTED_NATIVE.md records current API and snapshot rules — [Architecture L475–L479](ARCHITECTURE.md#L475-L479)
    - [ ] 7.1.2 Verify keep native ABI separate from QML API against current source — [Architecture L481–L483](ARCHITECTURE.md#L481-L483)
  - [ ] 7.2 Bind verified bytes to loaded library — [#71](https://github.com/YoungLionOrganization/LeoMiniGames/issues/71) — [Architecture L486–L492](ARCHITECTURE.md#L486-L492)
  - [ ] 7.3 Provide safe mode after native startup failure — [#70](https://github.com/YoungLionOrganization/LeoMiniGames/issues/70) — [Architecture L494–L500](ARCHITECTURE.md#L494-L500)
    - Evidence from 742f934dcccbdf56a1388fabc925d828cf4cd691 on Linux x86_64 with Qt 6.8.2. Direct GCC build of tests/test_native_startup.cpp and tests/native_startup_fixture.cpp reproduced exit 71 on repeat launch before the fix. Afterward, subprocess tests passed for interrupted initialization, safe mode, opt-in retry, failed marker writes and save preservation. See src/core/PluginManager.cpp and docs/TRUSTED_NATIVE.md. Full launcher and cross-platform CI pending.
  - [ ] 7.4 Validate native binary ABI before activation — [#69](https://github.com/YoungLionOrganization/LeoMiniGames/issues/69) — [Architecture L502–L508](ARCHITECTURE.md#L502-L508)
  - [ ] 7.5 Keep native authorization platform-specific — [Architecture L510–L514](ARCHITECTURE.md#L510-L514)
  - [ ] 7.6 Design signed native trust snapshots — [Architecture L516–L520](ARCHITECTURE.md#L516-L520)

### 8. Theme engine and marketplace (P1)

- [ ] 8.0 Theme engine and marketplace — [Architecture L522–L526](ARCHITECTURE.md#L522-L526)
  - [ ] 8.1 Preserve theme contract and one active theme — [Architecture L528–L530](ARCHITECTURE.md#L528-L530)
    - [x] 8.1.1 Document data-only themes, one active theme and semantic aliases — baseline: docs/THEMING.md defines data-only, one-active and semantic aliases — [Architecture L532–L536](ARCHITECTURE.md#L532-L536)
    - [ ] 8.1.2 Verify preserve theme contract and one active theme against current source — [Architecture L538–L540](ARCHITECTURE.md#L538-L540)
      - Partial evidence at 062b04871efa01c93ae93343e123606a4f77a1c4 · Debian 13 x86_64, GCC and Qt 6.8.2. Direct tests/test_theme_package.cpp build passed 66 assertions using generated RCC fixtures and isolated INI settings. Recreating ThemeManager restored the selected package. After corrupting its unmounted RCC, a new manager rejected reactivation and reported only the built-in theme active with valid geometry and color. No physical UI claim.
  - [ ] 8.2 Cache resolved tokens by revision — [#72](https://github.com/YoungLionOrganization/LeoMiniGames/issues/72) — [Architecture L543–L549](ARCHITECTURE.md#L543-L549)
  - [ ] 8.3 Validate essential typed overrides — [#73](https://github.com/YoungLionOrganization/LeoMiniGames/issues/73) — [Architecture L551–L557](ARCHITECTURE.md#L551-L557)
  - [ ] 8.4 Validate nested surface structures — [#74](https://github.com/YoungLionOrganization/LeoMiniGames/issues/74) — [Architecture L559–L565](ARCHITECTURE.md#L559-L565)
  - [ ] 8.5 Confine theme assets — [#75](https://github.com/YoungLionOrganization/LeoMiniGames/issues/75) — [Architecture L567–L573](ARCHITECTURE.md#L567-L573)
  - [ ] 8.6 Provide contrast and high-contrast recovery — [#76](https://github.com/YoungLionOrganization/LeoMiniGames/issues/76) — [Architecture L575–L581](ARCHITECTURE.md#L575-L581)
  - [ ] 8.7 Preview theme without global activation — [#77](https://github.com/YoungLionOrganization/LeoMiniGames/issues/77) — [Architecture L583–L589](ARCHITECTURE.md#L583-L589)
  - [ ] 8.8 Recover interrupted theme update — [#28](https://github.com/YoungLionOrganization/LeoMiniGames/issues/28) — [Architecture L591–L597](ARCHITECTURE.md#L591-L597)
    - Evidence from de9ece06586edbca2377b92bacb9a11e3216780a on Linux x86_64 using Qt 6.8.2 and GCC. tests/test_theme_package.cpp failed on the uncommitted candidate before the fix. All 57 assertions passed with src/core/ThemeManager.cpp, including simulated interrupted copy, failed deletion, stale writer, removal, corrupt index and legacy migration. Windows and power-loss durability remain unverified.
  - [ ] 8.9 Complete semantic token coverage — [Architecture L599–L603](ARCHITECTURE.md#L599-L603)
    - Partial evidence from 5e7d5f9ca420db3ab795582f61cc4ebd81d332f1 on Linux x86_64. python3 tools/validate_theme_arch.py identified literals in qml/Main.qml and qml/PressableSurface.qml before the fix and passed afterward. Qt 6.8.2 qmlcachegen compiled both. Default gap 12 and 72 focus width/offset pairs of 2 preserved. Visual and alternate palette tests pending.
  - [ ] 8.10 Qualify theme SDK and market UX — [Architecture L605–L609](ARCHITECTURE.md#L605-L609)

### 9. Input, viewport and accessibility (P1)

- [ ] 9.0 Input, viewport and accessibility — [Architecture L611–L615](ARCHITECTURE.md#L611-L615)
  - [ ] 9.1 Track physical and virtual action ownership — `389cb0d594d6bda6ea3a825f2ad5fd31648ba1e4` · Debian 13 / Qt 6.8.2 · src/core/GameInput.cpp · tests/test_input_reentrancy.cpp · offscreen /tmp/j106/input_reentrancy passed 24 assertions — [#31](https://github.com/YoungLionOrganization/LeoMiniGames/issues/31) — [Architecture L617–L623](ARCHITECTURE.md#L617-L623)
  - [ ] 9.2 Reset virtual joystick when unavailable — `389cb0d594d6bda6ea3a825f2ad5fd31648ba1e4` · Debian 13 / Qt 6.8.2 · qml/VirtualJoystick.qml · tests/test_virtual_joystick.cpp · QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software /tmp/j106/virtual_joystick passed hide/show, remap and destruction — [#90](https://github.com/YoungLionOrganization/LeoMiniGames/issues/90) — [Architecture L625–L631](ARCHITECTURE.md#L625-L631)
  - [ ] 9.3 Handle landscape and side safe areas — [#32](https://github.com/YoungLionOrganization/LeoMiniGames/issues/32) — [Architecture L633–L639](ARCHITECTURE.md#L633-L639)
    - Partial evidence at a6e1d06713a842b5e1b75e37996f1048489ce3cf · Debian x86_64, GCC and Qt 6.8.2. Direct build of tests/test_viewport_insets.cpp passed rotation, asymmetric cutouts, narrow content, legacy calls and retirement. In an offscreen qml/GameHost.qml harness with mock insets, a 915×412 preview with 44 on either side placed 871-wide content at x=44 or x=0. A 960-wide host with 20/10 margins reported 930. Native Qt 6.9+ device rotation remains unverified.
  - [ ] 9.4 Make shared pressable controls keyboard operable — [#87](https://github.com/YoungLionOrganization/LeoMiniGames/issues/87) — [Architecture L641–L647](ARCHITECTURE.md#L641-L647)
  - [ ] 9.5 Expose localized accessible action names — [#88](https://github.com/YoungLionOrganization/LeoMiniGames/issues/88) — [Architecture L649–L655](ARCHITECTURE.md#L649-L655)
  - [ ] 9.6 Cover RTL and large-text layouts — [#89](https://github.com/YoungLionOrganization/LeoMiniGames/issues/89) — [Architecture L657–L663](ARCHITECTURE.md#L657-L663)
  - [ ] 9.7 Fix Chess Arena layout — [#13](https://github.com/YoungLionOrganization/LeoMiniGames/issues/13) — [Architecture L665–L671](ARCHITECTURE.md#L665-L671)
  - [ ] 9.8 Audit Minesweeper and all game layouts — [Architecture L673–L677](ARCHITECTURE.md#L673-L677)

### 10. Audio, haptics and resource performance (P1)

- [ ] 10.0 Audio, haptics and resource performance — [Architecture L679–L683](ARCHITECTURE.md#L679-L683)
  - [ ] 10.1 Bound decoded audio memory — [#53](https://github.com/YoungLionOrganization/LeoMiniGames/issues/53) — [Architecture L685–L691](ARCHITECTURE.md#L685-L691)
  - [ ] 10.2 Define repeated effect polyphony — [#54](https://github.com/YoungLionOrganization/LeoMiniGames/issues/54) — [Architecture L693–L699](ARCHITECTURE.md#L693-L699)
  - [ ] 10.3 Recover from output-device and audio interruptions — [#55](https://github.com/YoungLionOrganization/LeoMiniGames/issues/55) — [Architecture L701–L707](ARCHITECTURE.md#L701-L707)
  - [ ] 10.4 Separate game mixer from global settings — [#56](https://github.com/YoungLionOrganization/LeoMiniGames/issues/56) — [Architecture L709–L715](ARCHITECTURE.md#L709-L715)
  - [ ] 10.5 Preserve audio/haptic lifecycle and cache identity — [Architecture L717–L721](ARCHITECTURE.md#L717-L721)
  - [ ] 10.6 Benchmark startup, memory and frame time — [Architecture L723–L727](ARCHITECTURE.md#L723-L727)
    - Partial evidence at 9d39cdee557e5421f616b962183736a72fbbf10a · tests/test_audio.cpp with tests/fixtures/audio/audio.qrc. On Debian 13 x86_64, GCC, Qt Multimedia 6.8.2 and FFmpeg, the direct build passed 46 assertions offscreen without a sink and in five runs with a private PulseAudio null sink. After pausing test_audio and closing the session, the old clip was destroyed and next_audio decoded PCM from its own relative music URL. No physical speaker or route change tested.
  - [ ] 10.7 Adopt adaptive resource lifetime policies — [Architecture L729–L733](ARCHITECTURE.md#L729-L733)

### 11. Localization and developer SDK quality (P1)

- [ ] 11.0 Localization and developer SDK quality — [Architecture L735–L739](ARCHITECTURE.md#L735-L739)
  - [ ] 11.1 Validate C++ and QML translation coverage — [#91](https://github.com/YoungLionOrganization/LeoMiniGames/issues/91) — [Architecture L741–L747](ARCHITECTURE.md#L741-L747)
  - [ ] 11.2 Support locale-aware plural categories — [#47](https://github.com/YoungLionOrganization/LeoMiniGames/issues/47) — [Architecture L749–L755](ARCHITECTURE.md#L749-L755)
  - [ ] 11.3 Bound translation cache and malformed bundles — `c052f39720074f2c625e606ce0028c4232f3da0e` · Debian 13 / Qt 6.8.2 · src/core/GameI18n.cpp · tests/test_game_services.cpp · direct g++ build, QT_QPA_PLATFORM=offscreen /tmp/services_test passed 112 assertions, python3 tools/source_guard.py passed — [#49](https://github.com/YoungLionOrganization/LeoMiniGames/issues/49) — [Architecture L757–L763](ARCHITECTURE.md#L757-L763)
  - [ ] 11.4 Maintain SDK quickstarts and schemas — [Architecture L765–L769](ARCHITECTURE.md#L765-L769)
  - [ ] 11.5 Keep translations and presentation data separated — [Architecture L771–L775](ARCHITECTURE.md#L771-L775)
  - [ ] 11.6 Design creator tooling and diagnostics — [Architecture L777–L781](ARCHITECTURE.md#L777-L781)

### 12. Developer Lab, diagnostics and identity (P0)

- [ ] 12.0 Developer Lab, diagnostics and identity — [Architecture L783–L787](ARCHITECTURE.md#L783-L787)
  - [ ] 12.1 Expire and revalidate developer authentication — [#95](https://github.com/YoungLionOrganization/LeoMiniGames/issues/95) — [Architecture L789–L795](ARCHITECTURE.md#L789-L795)
    - Evidence from 57f65942d444e0dbc740b83f019171ed2c7ce46b on Linux x86_64 with Qt 6.8.2. Direct GCC builds of tests/test_developer_manager.cpp (23 assertions), tests/test_credential_order.cpp (8 assertions) and tests/test_developer_import.cpp passed. src/core/DeveloperManager.cpp rejected expired responses, blocked actions before timer delivery and handled offline verification and key rotation. Synthetic transport only. Live revocation and platform keychains unverified.
  - [ ] 12.2 Prevent deferred RCC cleanup from retiring new import — `b2a8a55aaacb7d19815ab799cafbccae96ec91f6` · Debian 13 / Qt 6.8.2 · `src/core/DeveloperManager.cpp`, `tests/test_developer_import.cpp` · direct g++ build, `/tmp/d29/test /tmp/r35/fixture.rcc` (v0_7_modern), immediate same-file reimport, repeated entry reads after queued deletion and final cleanup passed. CI pending — [#29](https://github.com/YoungLionOrganization/LeoMiniGames/issues/29) — [Architecture L797–L803](ARCHITECTURE.md#L797-L803)
  - [ ] 12.3 Isolate diagnostics by engine generation — `8d7eafa89367704837185774347f57d2744a74ff` · Debian 13 / Qt 6.8.2 · src/core/PluginDiagnostics.cpp · direct g++ build /tmp/diag-test from tests/test_diagnostics_session.cpp passed delayed, reentrant, unload, host and same-ID checks. — [#50](https://github.com/YoungLionOrganization/LeoMiniGames/issues/50) — [Architecture L805–L811](ARCHITECTURE.md#L805-L811)
  - [ ] 12.4 Bound diagnostic bytes and redact private fields — [#51](https://github.com/YoungLionOrganization/LeoMiniGames/issues/51) — [Architecture L813–L819](ARCHITECTURE.md#L813-L819)
  - [ ] 12.5 Rate-limit GUI-thread diagnostic writes — `d7db33a15d8499f5a7a4e38ed87171a1a68d84b0` · Debian 13, Qt 6.8.2, g++ -std=c++20 with moc · `src/core/PluginDiagnostics.cpp`, `tests/test_diagnostics_rate.cpp` · `/tmp/rate-test && /tmp/diag-test && QT_QPA_PLATFORM=offscreen /tmp/platform-test` passed locally (10,000 identical warnings in 21 ms, 1 event, 10,936 suppressed across 11,000 calls, byte bound and shutdown drain passed). CI pending — [#52](https://github.com/YoungLionOrganization/LeoMiniGames/issues/52) — [Architecture L821–L827](ARCHITECTURE.md#L821-L827)
  - [ ] 12.6 Deliver opt-in crash/feedback flow — [Architecture L829–L833](ARCHITECTURE.md#L829-L833)
  - [ ] 12.7 Define publisher review workflow — [Architecture L835–L839](ARCHITECTURE.md#L835-L839)

### 13. Built-in games and content expansion (P1)

- [ ] 13.0 Built-in games and content expansion — [Architecture L841–L845](ARCHITECTURE.md#L841-L845)
  - [ ] 13.1 Add deterministic built-in rule fixtures — [#94](https://github.com/YoungLionOrganization/LeoMiniGames/issues/94) — [Architecture L847–L853](ARCHITECTURE.md#L847-L853)
  - [ ] 13.2 Update Minesweeper cells incrementally — [#93](https://github.com/YoungLionOrganization/LeoMiniGames/issues/93) — [Architecture L855–L861](ARCHITECTURE.md#L855-L861)
  - [ ] 13.3 Qualify existing six built-ins — [Architecture L863–L867](ARCHITECTURE.md#L863-L867)
  - [ ] 13.4 Expand game library through SDK first — [Architecture L869–L873](ARCHITECTURE.md#L869-L873)
  - [ ] 13.5 Plan more advanced content and multiplayer — [Architecture L875–L879](ARCHITECTURE.md#L875-L879)

### 14. Update service and installer lifecycle (P0)

- [ ] 14.0 Update service and installer lifecycle — [Architecture L881–L885](ARCHITECTURE.md#L881-L885)
  - [ ] 14.1 Verify signed update metadata freshness — [#83](https://github.com/YoungLionOrganization/LeoMiniGames/issues/83) — [Architecture L887–L893](ARCHITECTURE.md#L887-L893)
  - [ ] 14.2 Provide package-manager-aware Linux updates — [#84](https://github.com/YoungLionOrganization/LeoMiniGames/issues/84) — [Architecture L895–L901](ARCHITECTURE.md#L895-L901)
    - Evidence (3df34e1, Linux x86_64, Qt 6.8.2): src/core/LinuxPackage.h and tools/package/package_linux_distro.sh identify native package markers and portable or sandbox layouts. Direct GCC build of tests/test_update_navigation.cpp passed 46 assertions including synthetic layouts, ambiguous markers and validated release navigation. python3 tests/test_linux_installer.py passed 11 tests. Actual distro installs and CI pending.
  - [ ] 14.3 Validate update metadata and request ownership — [Architecture L903–L907](ARCHITECTURE.md#L903-L907)
  - [ ] 14.4 Exercise QtIFW maintenance lifecycle — [Architecture L909–L913](ARCHITECTURE.md#L909-L913)
  - [ ] 14.5 Test portable and distro package servicing — [Architecture L915–L919](ARCHITECTURE.md#L915-L919)
  - [x] 14.6 Reconcile published release metadata — `0416816c350494aaae9910c3c83b019bb769dabe` · Debian 13, GitHub releases/latest via gh api, git rev-parse and Python comparison confirmed publication on 2026-11-15, tag e674078 and 39 expected names against release/assets.json. README.md, RELEASES.md and release notes aligned. Metadata only, no binary verification — [Architecture L921–L925](ARCHITECTURE.md#L921-L925)
  - [ ] 14.7 Validate download-to-update journey — [Architecture L927–L931](ARCHITECTURE.md#L927-L931)

### 15. Cross-platform build and physical QA (P0)

- [ ] 15.0 Cross-platform build and physical QA — [Architecture L933–L937](ARCHITECTURE.md#L933-L937)
  - Android host dependency evidence from 86b6cad555ced8ca76246d6593f70500d7ee2159. The Microsoft feed returned HTTP 403 in #136 job 152829151504. tools/ci/install_android_openssl_deps.sh scopes APT to Ubuntu sources. On Debian 13, python3 tests/test_ci_scripts.py passed 24 tests including update failure propagation. APT --print-uris selected only the synthetic Ubuntu host. Ubuntu 24.04 runner verification pending.
  - Qt host dependencies at `bd4ac694a41e2c7595bf4a7368cf5cb2145c6bfa`. Job 156888681500 failed during apt update with HTTP 403 from the Microsoft feed. tools/ci/install_qt_host_deps.sh scopes Ubuntu 24.04 package lookup to Ubuntu sources. On Debian 13, python3 tests/test_ci_scripts.py passed 32 tests including update and install failure propagation. The 22 packages match install-qt-action b344308e. Ubuntu runner verification pending.
  - [ ] 15.1 Retain C++20 and Qt 6.8 source floor — [Architecture L939–L941](ARCHITECTURE.md#L939-L941)
    - [x] 15.1.1 Declare C++20 and Qt 6.8 source floor in CMake — baseline: CMakeLists.txt declares C++20 and Qt 6.8 — [Architecture L943–L947](ARCHITECTURE.md#L943-L947)
    - [ ] 15.1.2 Verify retain C++20 and Qt 6.8 source floor against current source — [Architecture L949–L951](ARCHITECTURE.md#L949-L951)
  - [ ] 15.2 Qualify Qt 6.12 and release kit migration — [Architecture L954–L958](ARCHITECTURE.md#L954-L958)
  - [ ] 15.3 Resolve Android universal Maven 429 — `f3539a52f823e5a7835e2c2ad89f9de45bd9355d` · Debian 13, `python3 tests/test_ci_scripts.py` passed 26 tests including simulated 429 cooldown, permanent errors and retry exhaustion in tools/ci/android_build_with_retry.sh. Cold/warm universal APK/AAB evidence pending — [#18](https://github.com/YoungLionOrganization/LeoMiniGames/issues/18) — [Architecture L960–L966](ARCHITECTURE.md#L960-L966)
  - [ ] 15.4 Resolve Android catalog HTTPS HTTP 403 — [#17](https://github.com/YoungLionOrganization/LeoMiniGames/issues/17) — [Architecture L968–L974](ARCHITECTURE.md#L968-L974)
    - DNS handling evidence from 98ec7638707adaf7805d10a4499e41a5c9b9fa92. Android x86_64 job 152824261505 failed before TLS with HostNotFound. On Debian 13, python3 tests/test_ci_scripts.py passed 23 tests including simulated recovery, persistent DNS failure and a certificate failure in tools/ci/android_smoke_test.sh. Live HTTP 403 and device validation remain open.
  - [ ] 15.5 Qualify physical Android ARM and low-memory devices — [Architecture L976–L980](ARCHITECTURE.md#L976-L980)
  - [ ] 15.6 Qualify Linux package matrix — [Architecture L982–L986](ARCHITECTURE.md#L982-L986)
  - [ ] 15.7 Qualify Windows baseline/AVX2/ARM64 — [Architecture L988–L992](ARCHITECTURE.md#L988-L992)
  - [ ] 15.8 Qualify macOS Intel/arm64/universal — [Architecture L994–L998](ARCHITECTURE.md#L994-L998)
  - [ ] 15.9 Qualify iOS/iPadOS device and simulator — [Architecture L1000–L1004](ARCHITECTURE.md#L1000-L1004)
  - [ ] 15.10 Prepare HarmonyOS as experimental — [Architecture L1006–L1010](ARCHITECTURE.md#L1006-L1010)
  - [ ] 15.11 Keep platform QA source/digest bound — [Architecture L1012–L1016](ARCHITECTURE.md#L1012-L1016)

### 16. Release engineering and package repository (P0)

- [ ] 16.0 Release engineering and package repository — [Architecture L1018–L1022](ARCHITECTURE.md#L1018-L1022)
  - [ ] 16.1 Preserve protected manual publication — [Architecture L1024–L1026](ARCHITECTURE.md#L1024-L1026)
    - [x] 16.1.1 Document protected manual release policy — baseline: RELEASES.md documents guarded manual policy — [Architecture L1028–L1032](ARCHITECTURE.md#L1028-L1032)
    - [ ] 16.1.2 Verify preserve protected manual publication against current source — [Architecture L1034–L1036](ARCHITECTURE.md#L1034-L1036)
  - [ ] 16.2 Pin release build environment inputs — [#96](https://github.com/YoungLionOrganization/LeoMiniGames/issues/96) — [Architecture L1039–L1045](ARCHITECTURE.md#L1039-L1045)
  - [ ] 16.3 Verify clean native repository clients — [#97](https://github.com/YoungLionOrganization/LeoMiniGames/issues/97) — [Architecture L1047–L1053](ARCHITECTURE.md#L1047-L1053)
  - [ ] 16.4 Generate independent SBOM and provenance — [#98](https://github.com/YoungLionOrganization/LeoMiniGames/issues/98) — [Architecture L1055–L1061](ARCHITECTURE.md#L1055-L1061)
  - [ ] 16.5 Validate update archive sizes and integrity — `6311ddab4f96d7e3433479df486e9852b0661d71` · Debian 13, 7-Zip 25.01, tools/release/validate_update_repositories.py verified 39 archives from updates fa4c8f5 with a locally generated manifest. python3 tests/test_package_validators.py passed 18 tests including wrong size and changed bytes with replaced SHA-1. Exact-build artifact round trip pending — [#99](https://github.com/YoungLionOrganization/LeoMiniGames/issues/99) — [Architecture L1063–L1069](ARCHITECTURE.md#L1063-L1069)
  - [ ] 16.6 Unblock Snap channel publication — [#19](https://github.com/YoungLionOrganization/LeoMiniGames/issues/19) — [Architecture L1071–L1077](ARCHITECTURE.md#L1071-L1077)
  - [ ] 16.7 Unblock OBS source publication — [#20](https://github.com/YoungLionOrganization/LeoMiniGames/issues/20) — [Architecture L1079–L1085](ARCHITECTURE.md#L1079-L1085)
  - [ ] 16.8 Optimize shared package storage — [Architecture L1087–L1091](ARCHITECTURE.md#L1087-L1091)
  - [ ] 16.9 Design safe Worker/R2 migration — [Architecture L1093–L1097](ARCHITECTURE.md#L1093-L1097)
  - [ ] 16.10 Keep artifact and release identity atomic — [Architecture L1099–L1103](ARCHITECTURE.md#L1099-L1103)
  - [ ] 16.11 Define storage and distribution budgets — [Architecture L1105–L1109](ARCHITECTURE.md#L1105-L1109)
  - [ ] 16.12 Qualify official store readiness — [Architecture L1111–L1115](ARCHITECTURE.md#L1111-L1115)

### 17. Website, catalog backend and service ownership (P0)

- [ ] 17.0 Website, catalog backend and service ownership — [Architecture L1117–L1121](ARCHITECTURE.md#L1117-L1121)
  - [ ] 17.1 Establish legacy PHP backend ownership — [#100](https://github.com/YoungLionOrganization/LeoMiniGames/issues/100) — [Architecture L1123–L1129](ARCHITECTURE.md#L1123-L1129)
  - [ ] 17.2 Verify publication authentication and audit lifecycle — [#101](https://github.com/YoungLionOrganization/LeoMiniGames/issues/101) — [Architecture L1131–L1137](ARCHITECTURE.md#L1131-L1137)
  - [ ] 17.3 Verify live catalog and developer portal availability — [Architecture L1139–L1143](ARCHITECTURE.md#L1139-L1143)
  - [ ] 17.4 Validate backend schema and transport — [Architecture L1145–L1149](ARCHITECTURE.md#L1145-L1149)
  - [ ] 17.5 Audit website download and content parity — [Architecture L1151–L1155](ARCHITECTURE.md#L1151-L1155)
  - [ ] 17.6 Define monitoring and incident response — [Architecture L1157–L1161](ARCHITECTURE.md#L1157-L1161)

### 18. Future YLSpec / YLPlugin / YLPkg integration (P2)

- [ ] 18.0 Future YLSpec / YLPlugin / YLPkg integration — [Architecture L1163–L1167](ARCHITECTURE.md#L1163-L1167)
  - [ ] 18.1 Specify inert inspection adapter — [Architecture L1169–L1173](ARCHITECTURE.md#L1169-L1173)
  - [ ] 18.2 Define wrapped RCC compatibility — [Architecture L1175–L1179](ARCHITECTURE.md#L1175-L1179)
  - [ ] 18.3 Define multi-host entrypoint selection — [Architecture L1181–L1185](ARCHITECTURE.md#L1181-L1185)
  - [ ] 18.4 Version permission registry — [Architecture L1187–L1191](ARCHITECTURE.md#L1187-L1191)
  - [ ] 18.5 Review compression/encryption/container limits — [Architecture L1193–L1197](ARCHITECTURE.md#L1193-L1197)
  - [ ] 18.6 Specify optional dependency delivery — [Architecture L1199–L1203](ARCHITECTURE.md#L1199-L1203)
  - [ ] 18.7 Gate future public associations — [Architecture L1205–L1209](ARCHITECTURE.md#L1205-L1209)

### 19. Future visual assets and platform expansion (P2)

- [ ] 19.0 Future visual assets and platform expansion — [Architecture L1211–L1215](ARCHITECTURE.md#L1211-L1215)
  - [ ] 19.1 Finalize .ylpix wire decisions — [Architecture L1217–L1221](ARCHITECTURE.md#L1217-L1221)
  - [ ] 19.2 Finalize .ylpxm model decisions — [Architecture L1223–L1227](ARCHITECTURE.md#L1223-L1227)
  - [ ] 19.3 Implement bounded inert decoder only after spec approval — [Architecture L1229–L1233](ARCHITECTURE.md#L1229-L1233)
  - [ ] 19.4 Qualify pixel fixtures and performance — [Architecture L1235–L1239](ARCHITECTURE.md#L1235-L1239)
  - [ ] 19.5 Evaluate web and additional OS targets — [Architecture L1241–L1245](ARCHITECTURE.md#L1241-L1245)

### 20. Product milestones and creator ecosystem (P2)

- [ ] 20.0 Product milestones and creator ecosystem — [Architecture L1247–L1251](ARCHITECTURE.md#L1247-L1251)
  - [ ] 20.1 Keep ad-free core product — [Architecture L1253–L1257](ARCHITECTURE.md#L1253-L1257)
  - [ ] 20.2 Prepare creator marketplace lifecycle — [Architecture L1259–L1263](ARCHITECTURE.md#L1259-L1263)
  - [ ] 20.3 Evaluate optional premium content and supporter model — [Architecture L1265–L1269](ARCHITECTURE.md#L1265-L1269)
  - [ ] 20.4 Define v0.8 feature scope — [Architecture L1271–L1275](ARCHITECTURE.md#L1271-L1275)
  - [ ] 20.5 Define beta, RC and 1.0 gates — [Architecture L1277–L1281](ARCHITECTURE.md#L1277-L1281)
  - [ ] 20.6 Define optional later service tiers — [Architecture L1283–L1287](ARCHITECTURE.md#L1283-L1287)

### 21. Verification, governance and agent workflow (P0)

- [ ] 21.0 Verification, governance and agent workflow — [Architecture L1289–L1293](ARCHITECTURE.md#L1289-L1293)
  - [ ] 21.1 Maintain stable IDs and architecture links — [Architecture L1295–L1299](ARCHITECTURE.md#L1295-L1299)
  - [ ] 21.2 Preserve owner atomic commit and license policy — [Architecture L1301–L1303](ARCHITECTURE.md#L1301-L1303)
    - [x] 21.2.1 Document atomic commit and source-available licensing policy — baseline: AGENTS.md and LICENSING.md document policy — [Architecture L1305–L1309](ARCHITECTURE.md#L1305-L1309)
    - [ ] 21.2.2 Verify preserve owner atomic commit and license policy against current source — [Architecture L1311–L1313](ARCHITECTURE.md#L1311-L1313)
  - [ ] 21.3 Map every open issue to a brief — [Architecture L1316–L1320](ARCHITECTURE.md#L1316-L1320)
  - [ ] 21.4 Require evidence for checkbox completion — [Architecture L1322–L1326](ARCHITECTURE.md#L1322-L1326)
  - [ ] 21.5 Add sanitizer/fuzz/static gates — [Architecture L1328–L1332](ARCHITECTURE.md#L1328-L1332)
  - [ ] 21.6 Separate platform and release evidence — [Architecture L1334–L1338](ARCHITECTURE.md#L1334-L1338)
  - [ ] 21.7 Maintain milestone dependency and evidence review — [Architecture L1340–L1344](ARCHITECTURE.md#L1340-L1344)

## Open issue coverage

Snapshot from GitHub open issues (not PRs), 2026-12-13. Links are references, not issue state changes. No issues were created, closed or relabeled.

| Issue | Brief |
| --- | --- |
| [#35](https://github.com/YoungLionOrganization/LeoMiniGames/issues/35) | 1.4 |
| [#33](https://github.com/YoungLionOrganization/LeoMiniGames/issues/33) | 1.5 |
| [#68](https://github.com/YoungLionOrganization/LeoMiniGames/issues/68) | 2.3 |
| [#57](https://github.com/YoungLionOrganization/LeoMiniGames/issues/57) | 3.3 |
| [#82](https://github.com/YoungLionOrganization/LeoMiniGames/issues/82) | 4.2 |
| [#78](https://github.com/YoungLionOrganization/LeoMiniGames/issues/78) | 4.3 |
| [#79](https://github.com/YoungLionOrganization/LeoMiniGames/issues/79) | 4.4 |
| [#81](https://github.com/YoungLionOrganization/LeoMiniGames/issues/81) | 4.5 |
| [#42](https://github.com/YoungLionOrganization/LeoMiniGames/issues/42) | 4.7 |
| [#43](https://github.com/YoungLionOrganization/LeoMiniGames/issues/43) | 4.8 |
| [#44](https://github.com/YoungLionOrganization/LeoMiniGames/issues/44) | 4.9 |
| [#24](https://github.com/YoungLionOrganization/LeoMiniGames/issues/24) | 4.10 |
| [#26](https://github.com/YoungLionOrganization/LeoMiniGames/issues/26) | 5.1 |
| [#27](https://github.com/YoungLionOrganization/LeoMiniGames/issues/27) | 5.2 |
| [#62](https://github.com/YoungLionOrganization/LeoMiniGames/issues/62) | 5.3 |
| [#63](https://github.com/YoungLionOrganization/LeoMiniGames/issues/63) | 5.4 |
| [#64](https://github.com/YoungLionOrganization/LeoMiniGames/issues/64) | 5.5 |
| [#65](https://github.com/YoungLionOrganization/LeoMiniGames/issues/65) | 5.6 |
| [#66](https://github.com/YoungLionOrganization/LeoMiniGames/issues/66) | 5.7 |
| [#67](https://github.com/YoungLionOrganization/LeoMiniGames/issues/67) | 5.8 |
| [#58](https://github.com/YoungLionOrganization/LeoMiniGames/issues/58) | 6.2 |
| [#59](https://github.com/YoungLionOrganization/LeoMiniGames/issues/59) | 6.3 |
| [#60](https://github.com/YoungLionOrganization/LeoMiniGames/issues/60) | 6.4 |
| [#61](https://github.com/YoungLionOrganization/LeoMiniGames/issues/61) | 6.5 |
| [#71](https://github.com/YoungLionOrganization/LeoMiniGames/issues/71) | 7.2 |
| [#70](https://github.com/YoungLionOrganization/LeoMiniGames/issues/70) | 7.3 |
| [#69](https://github.com/YoungLionOrganization/LeoMiniGames/issues/69) | 7.4 |
| [#72](https://github.com/YoungLionOrganization/LeoMiniGames/issues/72) | 8.2 |
| [#73](https://github.com/YoungLionOrganization/LeoMiniGames/issues/73) | 8.3 |
| [#74](https://github.com/YoungLionOrganization/LeoMiniGames/issues/74) | 8.4 |
| [#75](https://github.com/YoungLionOrganization/LeoMiniGames/issues/75) | 8.5 |
| [#76](https://github.com/YoungLionOrganization/LeoMiniGames/issues/76) | 8.6 |
| [#77](https://github.com/YoungLionOrganization/LeoMiniGames/issues/77) | 8.7 |
| [#28](https://github.com/YoungLionOrganization/LeoMiniGames/issues/28) | 8.8 |
| [#31](https://github.com/YoungLionOrganization/LeoMiniGames/issues/31) | 9.1 |
| [#90](https://github.com/YoungLionOrganization/LeoMiniGames/issues/90) | 9.2 |
| [#32](https://github.com/YoungLionOrganization/LeoMiniGames/issues/32) | 9.3 |
| [#87](https://github.com/YoungLionOrganization/LeoMiniGames/issues/87) | 9.4 |
| [#88](https://github.com/YoungLionOrganization/LeoMiniGames/issues/88) | 9.5 |
| [#89](https://github.com/YoungLionOrganization/LeoMiniGames/issues/89) | 9.6 |
| [#13](https://github.com/YoungLionOrganization/LeoMiniGames/issues/13) | 9.7 |
| [#53](https://github.com/YoungLionOrganization/LeoMiniGames/issues/53) | 10.1 |
| [#54](https://github.com/YoungLionOrganization/LeoMiniGames/issues/54) | 10.2 |
| [#55](https://github.com/YoungLionOrganization/LeoMiniGames/issues/55) | 10.3 |
| [#56](https://github.com/YoungLionOrganization/LeoMiniGames/issues/56) | 10.4 |
| [#91](https://github.com/YoungLionOrganization/LeoMiniGames/issues/91) | 11.1 |
| [#47](https://github.com/YoungLionOrganization/LeoMiniGames/issues/47) | 11.2 |
| [#49](https://github.com/YoungLionOrganization/LeoMiniGames/issues/49) | 11.3 |
| [#95](https://github.com/YoungLionOrganization/LeoMiniGames/issues/95) | 12.1 |
| [#29](https://github.com/YoungLionOrganization/LeoMiniGames/issues/29) | 12.2 |
| [#50](https://github.com/YoungLionOrganization/LeoMiniGames/issues/50) | 12.3 |
| [#51](https://github.com/YoungLionOrganization/LeoMiniGames/issues/51) | 12.4 |
| [#52](https://github.com/YoungLionOrganization/LeoMiniGames/issues/52) | 12.5 |
| [#94](https://github.com/YoungLionOrganization/LeoMiniGames/issues/94) | 13.1 |
| [#93](https://github.com/YoungLionOrganization/LeoMiniGames/issues/93) | 13.2 |
| [#83](https://github.com/YoungLionOrganization/LeoMiniGames/issues/83) | 14.1 |
| [#84](https://github.com/YoungLionOrganization/LeoMiniGames/issues/84) | 14.2 |
| [#18](https://github.com/YoungLionOrganization/LeoMiniGames/issues/18) | 15.3 |
| [#17](https://github.com/YoungLionOrganization/LeoMiniGames/issues/17) | 15.4 |
| [#96](https://github.com/YoungLionOrganization/LeoMiniGames/issues/96) | 16.2 |
| [#97](https://github.com/YoungLionOrganization/LeoMiniGames/issues/97) | 16.3 |
| [#98](https://github.com/YoungLionOrganization/LeoMiniGames/issues/98) | 16.4 |
| [#99](https://github.com/YoungLionOrganization/LeoMiniGames/issues/99) | 16.5 |
| [#19](https://github.com/YoungLionOrganization/LeoMiniGames/issues/19) | 16.6 |
| [#20](https://github.com/YoungLionOrganization/LeoMiniGames/issues/20) | 16.7 |
| [#100](https://github.com/YoungLionOrganization/LeoMiniGames/issues/100) | 17.1 |
| [#101](https://github.com/YoungLionOrganization/LeoMiniGames/issues/101) | 17.2 |

## Evidence ledger maintenance

For completed work append evidence to the leaf or a linked status report: revision, source paths, test/fixture, environment, command, expected and actual result, remaining gaps. For historical checked documentation/configuration facts no execution is asserted. Before publication reconcile the exact candidate with release/assets.json, platform QA and guarded workflow rules.
