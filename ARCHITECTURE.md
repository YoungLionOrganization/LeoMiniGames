# LeoMiniGames — Architecture and engineering requirements

Audit baseline: `e07797343fbfe91c5f2b07273da4039cb4020855` (main, 2026-12-13). Current source declares 0.7.5; [GitHub release v0.7.5](https://github.com/YoungLionOrganization/LeoMiniGames/releases/tag/v0.7.5) was published 2026-11-15. The current README and RELEASES.md have stale status; see 14.6. This document does not change release policy or advertise unverified capabilities.

## Shared preamble

This is a living architecture contract: existing behavior, target requirements and speculative integrations are distinguished. A planned requirement is not a claim of implementation. The granular [ROADMAP.md](ROADMAP.md) is the evidence ledger; [AGENTS.md](AGENTS.md) governs changes. Read this preamble, then only the requirement, ancestors and dependencies selected by its roadmap line range.

### System boundary

- C++20 / Qt 6 / Qt Quick host, built-in games, external RCC content, theme engine, trusted native plugins and versioned SDK facades.
- Data plane: game saves/settings/stats and package storage; control plane: registry, lifecycle, trust, permissions, catalog, updates and developer identity.
- Distribution plane: CI, package builders, installer, native repos, website/API/CDN and protected publication. Live services are independently deployed.
- Current compatibility: raw RCC rcc-v1, legacy API adapters, QML API 0.7, native ABI 1.0; preserve old valid content and do not weaken trust.
- Design principles: modularity, cross-platform capability checks, offline-first game operation, ad-free, bounded resources, no unnecessary dependencies, semantic theme tokens and localization.

```mermaid
flowchart TD
  UI[Qt Quick host] --> REG[Game registry]
  REG --> BUILTIN[Built-in games]
  REG --> RCC[L1/L2 RCC]
  REG --> NATIVE[Reviewed L3 native]
  UI --> LIFE[Session lifecycle]
  LIFE --> SDK[Scoped SDK services]
  SDK --> SAVE[Per-game durable storage]
  SDK --> AUDIO[Input / audio / viewport]
  CAT[Remote catalogs] --> INSPECT[Inert inspection / trust]
  INSPECT --> TX[Transactional installation]
  TX --> REG
  THEME[Data-only themes] --> UI
  RELEASE[Signed release / package repository] --> UPD[Update service]
  UPD --> UI
```

The diagram is a conceptual ownership model, not a claim that every target boundary is implemented. Architecture references below identify inspection entrypoints, not exhaustive source inventories. Existing specialized docs remain normative for implemented wire formats, licenses and release gates.

### Delivery and status

- P0: current reliability/security/release blockers; P1: quality, SDK and content; P2: future designs after prerequisites and owner approval. Independent tasks may proceed without delaying P0.
- Order: 1–7 and 12 (trust, lifecycle, storage and packages) → 14–17 (servicing/distribution) alongside 21 (verification) → 8–11 and 13 (quality/content) → 18–20 (future). See roadmap for cross-cutting dependencies.
- No forced migrations, advertising, automatic store publication, new paid dependency, or unsupported platform claim. Preserve licensing, CLA and publisher rules.
- Before changing API/ABI, package format, identity, storage, trust or platform policy, document compatibility, threat model, migration/rollback and tests. Use a separate decision for unresolved formats.
- Save Transfer belongs to planned v0.8; store publication was historically deferred until January 2027 at earliest. No release date is guaranteed.

Primary references: [README.md](README.md), [LICENSING.md](LICENSING.md), [SECURITY.md](SECURITY.md), [BUILD_MATRIX.md](BUILD_MATRIX.md), [RELEASES.md](RELEASES.md), [developer guide](docs/DEVELOPER_GUIDE.md), [next patches](docs/roadmap/NEXT_PATCHES.md), [HarmonyOS](docs/roadmap/HARMONYOS.md), [pixel formats](docs/roadmap/PIXEL_FORMATS.md).


## 1.0 Catalog compatibility and registry

**Priority:** P0. **Ownership / inspection:** src/CatalogCompat.cpp; src/core/PackageCompatibility.h; src/core/GameRegistry.cpp; tests/test_catalog_compat.cpp; tests/test_rcc_compat.cpp.

A single registry presents built-in, legacy, modern and trusted-native games; catalog metadata describes compatibility, never grants trust or overwrites installed identity. Raw RCC and API 0.7 are retained.

### 1.1 Load a supported API 0.7 fixture

**Contract:** Load a supported API 0.7 fixture. Preserve the parent contract and existing compatibility.

**Acceptance:** Select the expected entry, expose the negotiated API and required capabilities, and record the fixture and revision.

### 1.2 Reject an incompatible fixture without displacing the installed version

**Contract:** Reject an incompatible fixture without displacing the installed version. Preserve the parent contract and existing compatibility.

**Acceptance:** Unknown required capabilities or unsupported minimum API fail closed; the previous installed entry remains playable.

### 1.3 Preserve rcc-v1 and additive manifests

**Contract:** Preserve rcc-v1 and additive manifests. Keep documented baseline and runtime verification separate.

#### 1.3.1 Document the rcc-v1 compatibility contract

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** docs/PLUGIN_FORMAT.md documents the contract.

#### 1.3.2 Verify preserve rcc-v1 and additive manifests against current source

**Acceptance:** Keep id/name/version/entry and optional icon fields valid for v0.5/v0.6 fixtures; do not force a new container or API declaration.


### 1.4 Prevent registry ID collisions

**Contract:** GameRegistry reserves built-in and trusted-native IDs in ModManager on refresh. Check before download and before committing a replacement. Show conflicts on mod cards and retain removal for previously installed RCCs.

**Acceptance:** Reject or explicitly resolve a catalog/native/built-in ID collision before committing installation; the library and installed model agree.

**Issues:** [#35](https://github.com/YoungLionOrganization/LeoMiniGames/issues/35) — Catalog mods can install successfully but be hidden by native game ID collisions.

### 1.5 Consume bounded catalog pagination

**Contract:** Stage numbered mod and theme pages in provider order. Limit a refresh to 20 pages, 2,000 unique entries and 8 MiB total. Preserve the last complete model on failure or cancellation.

**Acceptance:** Follow validated cursors with cancellation, deduplication, cycle/page limits and stable sorting; page two becomes discoverable without stale results.

**Issues:** [#33](https://github.com/YoungLionOrganization/LeoMiniGames/issues/33) — Catalog pagination is not consumed; later entries become unreachable.

### 1.6 Separate installed and remote metadata

**Contract:** Separate installed and remote metadata. Preserve the parent contract and existing compatibility.

**Acceptance:** Catalog refresh cannot rewrite installed manifest, version, entrypoint, trust or digest; restart and offline launch use validated local metadata.

### 1.7 Centralize SemVer and capability negotiation

**Contract:** Centralize SemVer and capability negotiation. Preserve the parent contract and existing compatibility.

**Acceptance:** Use shared parsing for installed, catalog, theme and updater decisions; test malformed, prerelease and missing required version data.

### 1.8 Refresh library without restart

**Contract:** Refresh library without restart. Preserve the parent contract and existing compatibility.

**Acceptance:** Install, update, remove and failed operations refresh one registry view with stable selection, search, filters and error states.

## 2.0 Installed trust and provenance

**Priority:** P0. **Ownership / inspection:** src/InstalledTrustSnapshot.cpp; src/CatalogTrustInfo.cpp; src/core/PublisherTrustResolver.cpp; tests/test_catalog_trust.cpp; tests/test_publisher_trust_resolver.cpp.

Trust is a locally enforced decision separate from format validity, transport and catalog badges. The installed snapshot binds verified identity to a particular artifact.

### 2.1 Reopen trusted installation and compare saved provenance

**Contract:** Reopen trusted installation and compare saved provenance. Preserve the parent contract and existing compatibility.

**Acceptance:** Round-trip publisher, reviewed level, package identity and digest across cold startup; missing evidence does not elevate trust.

### 2.2 Prevent mutable catalog labels from elevating installed trust

**Contract:** Prevent mutable catalog labels from elevating installed trust. Preserve the parent contract and existing compatibility.

**Acceptance:** Mutate verified/official fields remotely and prove installed provenance is unchanged until a new authorized verification.

### 2.3 Verify independent publisher signatures

**Contract:** Verify independent publisher signatures. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Define signed canonical payload, trusted key IDs, revocation and rotation; reject valid digest with missing/invalid signature wherever signature policy requires it.

**Issues:** [#68](https://github.com/YoungLionOrganization/LeoMiniGames/issues/68) — Verify package publisher signatures independently of catalog digest.

### 2.4 Separate compatibility, authenticity, and review

**Contract:** Separate compatibility, authenticity, and review. Preserve the parent contract and existing compatibility.

**Acceptance:** Maintain distinct user-facing states for hash, signature, publisher review and supported host API; never equate HTTPS or SHA-256 with signer authority.

### 2.5 Freeze authorization and revocation semantics

**Contract:** Freeze authorization and revocation semantics. Preserve the parent contract and existing compatibility.

**Acceptance:** Specify offline trust expiry, revocation behavior and downgrade/reinstall policy; negative fixtures cannot acquire L3 authority through manifest or badge text.

## 3.0 Session recovery and lifecycle

**Priority:** P0. **Ownership / inspection:** src/core/AppController.cpp; src/core/GameRuntime.cpp; src/core/GameLifecycle.cpp; src/core/ExternalGameRuntime.cpp; tests/test_builtin_persistence.cpp; tests/test_lifecycle_reentrancy.cpp; tests/test_external_session.cpp.

One active session owns its engine and services. Lifecycle transitions are generation-bound and safe under synchronous callbacks; durable state remains independent of the catalog and UI.

### 3.1 Resume built-in session after a cold start

**Contract:** Resume built-in session after a cold start. Preserve the parent contract and existing compatibility.

**Acceptance:** Save and restart each supported built-in; validate rules and state before restoring and compare the resumed state.

### 3.2 Open a damaged save without harming other games

**Contract:** Open a damaged save without harming other games. Preserve the parent contract and existing compatibility.

**Acceptance:** Corrupt primary, backup and header independently; isolate the failing game and do not force-save over unrecoverable state.

### 3.3 Scope SDK ownership to the session generation

**Contract:** Scope SDK ownership to the session generation. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Bind facade, callbacks, network replies and permissions to immutable session identity; retired engine cannot access or mutate the replacement.

**Issues:** [#57](https://github.com/YoungLionOrganization/LeoMiniGames/issues/57) — Enforce session-bound SDK service ownership.

### 3.4 Define session teardown ordering

**Contract:** Define session teardown ordering. Preserve the parent contract and existing compatibility.

**Acceptance:** Stop input, clocks, audio and pending requests; persist valid state; detach view, destroy engine and release resources without use-after-free or reentrant close.

### 3.5 Handle suspend, resume and background

**Contract:** Handle suspend, resume and background. Preserve the parent contract and existing compatibility.

**Acceptance:** Test OS interruption, minimize, navigation, Android activity recreation and explicit quit; pause timers and input, recover only current session.

### 3.6 Keep lifecycle reentrancy regression fixtures

**Contract:** Keep lifecycle reentrancy regression fixtures. Preserve the parent contract and existing compatibility.

**Acceptance:** Exercise replacement from callbacks, object deletion and delayed cleanup with QPointer/generation guards; no stale events or duplicated transitions.

## 4.0 Save, settings and durable storage

**Priority:** P0. **Ownership / inspection:** src/core/GameSave.cpp; src/core/GameSettings.cpp; src/core/GameStats.cpp; src/core/Achievements.cpp; src/core/StorageLock.cpp; tests/test_save_safety.cpp; tests/test_game_services.cpp; docs/SAVE_SYSTEM.md.

Game identity owns saves/settings/stats independently. The documented LMGSAVE CBOR framing and QSaveFile atomic replacement remain compatible. Durability and user-visible success must agree.

### 4.1 Preserve LMGSAVE framing and backup contract

**Contract:** Preserve LMGSAVE framing and backup contract. Keep documented baseline and runtime verification separate.

#### 4.1.1 Document LMGSAVE framing and atomic backup behavior

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** docs/SAVE_SYSTEM.md describes framing and atomic backup.

#### 4.1.2 Verify preserve LMGSAVE framing and backup contract against current source

**Acceptance:** Retain magic, bounded CBOR header, schema/version, game ID and SHA-256; compatibility fixtures load old valid files.


### 4.2 Confine portable save slot identity

**Contract:** Treat ASCII case variants as a single portable identity and retain exact legacy spelling. Reject ambiguous siblings, device names and redirected save roots, game directories or slot files. See docs/SAVE_SYSTEM.md for recovery. **Evidence:** `5948946b5a0883b4048f35fbab3df71b6ae2975d` · Debian 13 / Qt 6.8.2 · src/core/GameSave.cpp · direct g++ build /tmp/test_save from tests/test_save_safety.cpp passed 169 assertions, including case aliases, collisions and linked paths. Windows link fixture depends on local privileges.

**Acceptance:** Define canonical case and reserved-name rules across OSes; reject separators, traversal, symlinks and collisions before access; existing valid slots migrate safely.

**Issues:** [#82](https://github.com/YoungLionOrganization/LeoMiniGames/issues/82) — Make slot path identity portable and confined.

### 4.3 Enforce aggregate save quotas

**Contract:** GameSave serializes local mutations under the host storage lock and checks per-game slot count and peak staged bytes before backup rotation, primary commit or restore. See docs/SAVE_SYSTEM.md for defaults and recovery.

**Acceptance:** Bound slots, primary/backup and staged bytes per game; preflight before mutation and ensure concurrent operations cannot exceed budget.

**Issues:** [#78](https://github.com/YoungLionOrganization/LeoMiniGames/issues/78) — Enforce aggregate save slot quotas before disk writes.

### 4.4 Bound in-memory value complexity

**Contract:** GameSave checks native and JavaScript values, migration output and aggregate snapshot cost before replacing state. See docs/SAVE_SYSTEM.md for supported types and limits. **Evidence:** `6a3bb7efefd53cbfa33f614b75418a69f9a8188a` · Debian 13 / Qt 6.8.2 · src/core/GameSave.cpp · direct g++ builds of tests/test_save_safety.cpp and tests/test_builtin_persistence.cpp passed 158 and 77 assertions respectively (offscreen). Remote CI pending.

**Acceptance:** Enforce aggregate nodes, nesting, key/string lengths and serialization budget before writing; failure preserves last good state.

**Issues:** [#79](https://github.com/YoungLionOrganization/LeoMiniGames/issues/79) — Validate in-memory save value complexity before serialization.

### 4.5 Deliver user-controlled backup and restore

**Contract:** Deliver user-controlled backup and restore. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** For v0.8 candidate, provide export/import with preview, game/schema validation, duplicate choice, atomic rollback, offline operation and no cross-game overwrite.

**Issues:** [#81](https://github.com/YoungLionOrganization/LeoMiniGames/issues/81) — Provide user-controlled backup and restore of game saves.

### 4.6 Validate migrations before committing

**Contract:** Validate migrations before committing. Preserve the parent contract and existing compatibility.

**Acceptance:** Require ordered migration chain; verify missing/throwing migrations and invalid snapshots do not relabel or replace old data.

### 4.7 Enforce settings schema at write time

**Contract:** GameSettings validates declared version 1 rules and defaults before writing. Schema-free packages retain legacy behavior. See docs/sdk/SETTINGS_API.md.

**Acceptance:** Check declared keys/types/ranges/defaults; reject invalid values without silently coercing or changing previously saved data.

**Issues:** [#42](https://github.com/YoungLionOrganization/LeoMiniGames/issues/42) — Enforce per-game settings schema at write time.

### 4.8 Bound per-game settings storage

**Contract:** Bound per-game settings storage. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Limit key count, key length, value complexity and total bytes; isolate games and handle malformed stored values.

**Issues:** [#43](https://github.com/YoungLionOrganization/LeoMiniGames/issues/43) — Bound per-game settings storage consumption.

### 4.9 Report durable settings commit failures

**Contract:** SettingsManager checks sync status and restores cached preferences on failure. GameSettings signals failed writes and the host preferences screen displays a localized storage error. See docs/SETTINGS_SYSTEM.md. **Evidence:** `964fbe1c58c67cac4dda47567949e90f04f67665` · Debian 13 / Qt 6.8.2 · src/core/SettingsManager.cpp · direct g++ build /tmp/settings_commit (tests/test_settings_commit.cpp) passed blocked storage, file limit, rollback and retry. qmlcachegen compiled qml/SettingsPage.qml.

**Acceptance:** Propagate sync/status failures through API/UI; test read-only storage, quota failure and retry.

**Issues:** [#44](https://github.com/YoungLionOrganization/LeoMiniGames/issues/44) — Report durable settings commit failures.

### 4.10 Report statistics and achievement durability

**Contract:** GameStats and Achievements publish committed values and retain failed changes for retry within the current game. See docs/sdk/STATS_FEEDBACK_API.md for retry and signal semantics.

**Acceptance:** Return failure when persistent storage fails; make retries idempotent and avoid announcing unlocks that were not committed.

**Issues:** [#24](https://github.com/YoungLionOrganization/LeoMiniGames/issues/24) — Statistics and achievement APIs report success despite failed storage writes.

### 4.11 Validate lock, disk full and crash recovery

**Contract:** Validate lock, disk full and crash recovery. Preserve the parent contract and existing compatibility.

**Acceptance:** Fault-inject every write/rename boundary including concurrent processes; verify original or new valid state, never partial state.

### 4.12 Separate saves, settings and credentials

**Contract:** Separate saves, settings and credentials. Preserve the parent contract and existing compatibility.

**Acceptance:** No secret or unrelated game data in exports; use platform-specific paths, OS keychain and explicit storage ownership.

## 5.0 Package installation and RCC safety

**Priority:** P0. **Ownership / inspection:** src/core/ModManager.cpp; src/core/RccPackageInspector.cpp; src/core/PackagePaths.h; src/core/NetworkSafety.h; tests/test_catalog_operations.cpp; tests/test_rcc_compat.cpp; tests/test_package_validators.py.

Installation is a recoverable transaction: inspect metadata without execution, validate identity and policy, stage bytes, commit atomically, then update registry. A failure preserves the prior working package.

### 5.1 Recover corrupt or missing installed index

**Contract:** Mirror each committed installed index atomically. Validate package paths, RCC identity and API compatibility before repairing a missing or corrupt primary from the mirror. Retain damaged metadata for diagnosis and grant no publisher trust from either copy.

**Acceptance:** Rebuild from validated on-disk manifests without trusting arbitrary files; quarantine bad entries and expose recovery diagnostics.

**Issues:** [#26](https://github.com/YoungLionOrganization/LeoMiniGames/issues/26) — Missing or corrupt installed index makes existing packages disappear.

### 5.2 Recover interrupted same-version reinstall

**Contract:** Each install gets a unique directory. The atomic index binds the committed file to its verified SHA-256, independent of the advertised version. Keep the old bytes until commit. Ignore unreferenced candidates after restart.

**Acceptance:** Use immutable hash identity/staging and an explicit commit marker or equivalent deterministic recovery; inject crash at each transition.

**Issues:** [#27](https://github.com/YoungLionOrganization/LeoMiniGames/issues/27) — Interrupted same-version reinstall lacks deterministic rollback recovery.

### 5.3 Limit RCC expanded resource bytes

**Contract:** Limit RCC packages and stored data to 64 MiB, expanded resources to 128 MiB, files to 10,000 and paths to 32 directory levels. Inspect Qt resource sizes before opening content. Apply the per-file limits in docs/PLUGIN_FORMAT.md.

**Acceptance:** Bound compressed and expanded totals, individual sizes, counts, nesting and checked arithmetic before allocation or mount.

**Issues:** [#62](https://github.com/YoungLionOrganization/LeoMiniGames/issues/62) — Limit RCC aggregate uncompressed resources.

### 5.4 Fuzz RCC and manifest inspection

**Contract:** Fuzz RCC and manifest inspection. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Run malformed, truncated, oversized, duplicate and invalid namespace cases with sanitizers and seeded fuzz corpus; no execution during inspection.

**Issues:** [#63](https://github.com/YoungLionOrganization/LeoMiniGames/issues/63) — Fuzz RCC package inspection and manifest handling.

### 5.5 Preserve previous RCC import on validation failure

**Contract:** Verify the independent candidate copy, inspect its manifest and API, check registry collisions and confirm mounting before retiring the previous import. A close veto rolls back the candidate.

**Acceptance:** Stage and validate replacement before swapping current import; invalid hash/copy/manifest leaves old import usable.

**Issues:** [#64](https://github.com/YoungLionOrganization/LeoMiniGames/issues/64) — Make local RCC import failure preserve previous valid package.

### 5.6 Cancel package downloads

**Contract:** Cancel package downloads. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Expose cancel with deterministic cleanup, generation invalidation, progress and retry; cancellation must not uninstall the active package.

**Issues:** [#65](https://github.com/YoungLionOrganization/LeoMiniGames/issues/65) — Add explicit cancel operation for package downloads.

### 5.7 Bound aggregate download resources

**Contract:** Bound aggregate download resources. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Limit parallel jobs, aggregate bytes and temporary disk usage across mod/theme operations; test queue, cancellation and release of reservations.

**Issues:** [#66](https://github.com/YoungLionOrganization/LeoMiniGames/issues/66) — Bound combined concurrent package downloads.

### 5.8 Constrain package redirects

**Contract:** Constrain package redirects. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Validate every redirect target against scheme, origin/allowlist and credentials policy; deny private or disallowed destinations; preserve authorized CDN flows.

**Issues:** [#67](https://github.com/YoungLionOrganization/LeoMiniGames/issues/67) — Validate package redirect destinations against download policy.

### 5.9 Bind tickets to catalog identity

**Contract:** Bind tickets to catalog identity. Preserve the parent contract and existing compatibility.

**Acceptance:** Ticket cannot substitute digest, expected length or package identity; stale catalog generations cancel pending work.

### 5.10 Validate mount namespace and removal

**Contract:** Validate mount namespace and removal. Preserve the parent contract and existing compatibility.

**Acceptance:** Reject path traversal, duplicate IDs and outside-resource entries; unregister only retired mount when no active session references it.

### 5.11 Document install/reinstall/remove state machine

**Contract:** Document install/reinstall/remove state machine. Preserve the parent contract and existing compatibility.

**Acceptance:** Test clean installation, upgrade, reinstall, disk full, crash, cancel, rollback and uninstall across host restart; no orphaned active entries.

## 6.0 Runtime isolation and SDK execution

**Priority:** P0. **Ownership / inspection:** src/core/ExternalGameRuntime.cpp; src/core/GameResources.cpp; src/core/GameRuntime.cpp; src/core/GameClock.cpp; src/core/GameRandom.cpp; src/core/GameEvents.h; tests/test_external_session.cpp; tests/test_game_services.cpp; docs/PLUGIN_LEVELS.md.

L1 is legacy/basic QML/JS, L2 modern RCC with scoped services, L3 reviewed native. Separate QQmlEngine is not an OS security sandbox; do not promise containment beyond enforced policy.

### 6.1 Document and enforce L1/L2/L3 capability boundaries

**Contract:** Document and enforce L1/L2/L3 capability boundaries. Keep documented baseline and runtime verification separate.

#### 6.1.1 Document L1/L2/L3 levels and RCC authority limits

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** docs/PLUGIN_LEVELS.md and docs/PLUGIN_FORMAT.md define levels.

#### 6.1.2 Verify document and enforce L1/L2/L3 capability boundaries against current source

**Acceptance:** Preserve L1 legacy adapters and API 0.7 L2 service contract; ordinary RCC cannot grant native execution.


### 6.2 Define enforceable external QML isolation

**Contract:** Define enforceable external QML isolation. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Threat-model imports, context objects, URL schemes and resource access; design process isolation or equivalent enforcement for untrusted code with bounded IPC; explicitly label residual risk until proven.

**Issues:** [#58](https://github.com/YoungLionOrganization/LeoMiniGames/issues/58) — Define enforceable QML package isolation policy.

### 6.3 Scope external network permissions

**Contract:** Scope external network permissions. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Replace blanket capability with versioned destination/purpose policies; default deny, validate each redirect and protect private networks; preserve explicitly supported legacy behavior only within safe policy.

**Issues:** [#59](https://github.com/YoungLionOrganization/LeoMiniGames/issues/59) — Limit network capability scope for external games.

### 6.4 Bound game network resources

**Contract:** Bound game network resources. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Enforce per-session concurrency, request/response sizes, timeouts and total budget; cancel on retirement and isolate late replies.

**Issues:** [#60](https://github.com/YoungLionOrganization/LeoMiniGames/issues/60) — Bound external game network resource consumption.

### 6.5 Bound external component startup

**Contract:** Bound external component startup. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Profile cold/warm component load; set cancellable startup budget, avoid unbounded GUI blocking, test slow/invalid components and show recovery UI.

**Issues:** [#61](https://github.com/YoungLionOrganization/LeoMiniGames/issues/61) — Profile and bound external component startup cost.

### 6.6 Define deterministic simulation services

**Contract:** Define deterministic simulation services. Preserve the parent contract and existing compatibility.

**Acceptance:** Inject seeded GameRandom and controllable GameClock for fixtures; pause clocks on lifecycle events; bound event dispatch and prevent stale subscribers.

### 6.7 Maintain legacy and modern compatibility adapters

**Contract:** Maintain legacy and modern compatibility adapters. Preserve the parent contract and existing compatibility.

**Acceptance:** Exercise legacy App/Audio/Settings/Language facades and modern SDK examples; avoid exposing unrestricted host objects.

### 6.8 Version public SDK service contracts

**Contract:** Version public SDK service contracts. Preserve the parent contract and existing compatibility.

**Acceptance:** Track host API, game API, manifest schema and native ABI independently; changes additive until approved migration, with compatibility and negative tests.

### 6.9 Design process-isolated runtime migration

**Contract:** Design process-isolated runtime migration. Preserve the parent contract and existing compatibility.

**Acceptance:** Compare supported OS IPC/sandbox primitives, startup/memory overhead and restrictions; approve design before implementing, retain offline legacy compatibility where safely possible.

## 7.0 Trusted native plugin ABI

**Priority:** P0. **Ownership / inspection:** src/core/PluginManager.cpp; src/sdk/IGamePlugin.h; native-sdk; docs/TRUSTED_NATIVE.md; docs/sdk/NATIVE_API.md.

L3 is not an RCC flag or a quality rating. It requires independently reviewed publisher/artifact identity, supported platform and a matching native ABI. Native in-process code is privileged, not sandboxed.

### 7.1 Keep native ABI separate from QML API

**Contract:** Keep native ABI separate from QML API. Keep documented baseline and runtime verification separate.

#### 7.1.1 Document distinct native and QML API versions

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** docs/TRUSTED_NATIVE.md records current API and snapshot rules.

#### 7.1.2 Verify keep native ABI separate from QML API against current source

**Acceptance:** Retain native API 1/IID 1.0 and host QML API 0.7 independently; compile SDK sample with matching kit.


### 7.2 Bind verified bytes to loaded library

**Contract:** Bind verified bytes to loaded library. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Prevent hash-check/load TOCTOU via private immutable verified copy or platform-equivalent binding; reject symlinks and changes; verify actual loaded identity.

**Issues:** [#71](https://github.com/YoungLionOrganization/LeoMiniGames/issues/71) — Bind verified native plugin identity to loaded artifact.

### 7.3 Provide safe mode after native startup failure

**Contract:** Provide safe mode after native startup failure. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Persist startup guard, offer safe mode/disable culprit and recover launch after crash; document that in-process hangs require external watchdog or restart.

**Issues:** [#70](https://github.com/YoungLionOrganization/LeoMiniGames/issues/70) — Provide safe mode after native plugin startup failure.

### 7.4 Validate native binary ABI before activation

**Contract:** Validate native binary ABI before activation. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Inspect architecture, binary format, compiler/runtime/Qt compatibility and exported IID before load; mismatch gives safe actionable diagnostic.

**Issues:** [#69](https://github.com/YoungLionOrganization/LeoMiniGames/issues/69) — Validate L3 plugin binary ABI before activation.

### 7.5 Keep native authorization platform-specific

**Contract:** Keep native authorization platform-specific. Preserve the parent contract and existing compatibility.

**Acceptance:** Do not enable dynamic L3 on Android/iOS/iPadOS/HarmonyOS without platform review; require authorized publisher evidence, dependency/license review and supported ABI.

### 7.6 Design signed native trust snapshots

**Contract:** Design signed native trust snapshots. Preserve the parent contract and existing compatibility.

**Acceptance:** Define canonical signature and key rotation, revocation, expiry, offline constraints, integrity and atomic snapshot update; reserved signature field is not existing verification.

## 8.0 Theme engine and marketplace

**Priority:** P1. **Ownership / inspection:** src/core/ThemeManager.cpp; src/core/ThemeCatalogManager.cpp; qml/Constants.qml; qml/Theme.qml; qml/ThemeSurface.qml; tests/test_theme_package.cpp; tools/validate_theme_arch.py; docs/THEMING.md.

One active theme, data-only RCC, semantic aliases, protected gameplay primitives, safe built-in fallback. Built-in Bronze Espresso is documented with 300+ color tokens and 5,000+ aliases; no game code executes from theme payload.

### 8.1 Preserve theme contract and one active theme

**Contract:** Preserve theme contract and one active theme. Keep documented baseline and runtime verification separate.

#### 8.1.1 Document data-only themes, one active theme and semantic aliases

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** docs/THEMING.md defines data-only, one-active and semantic aliases.

#### 8.1.2 Verify preserve theme contract and one active theme against current source

**Acceptance:** Keep Themes Explore/Installed separate from games; theme selection persists, fallback is always available and active removal is safe.


### 8.2 Cache resolved tokens by revision

**Contract:** Cache resolved tokens by revision. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Cache resolved typed values and negative results per revision; invalidate on theme change; benchmark repeated alias lookups and memory.

**Issues:** [#72](https://github.com/YoungLionOrganization/LeoMiniGames/issues/72) — Cache resolved theme tokens by revision.

### 8.3 Validate essential typed overrides

**Contract:** Validate essential typed overrides. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Validate colors/metrics/strings and numeric bounds before activation; invalid critical token falls back safely or rejects package, not transparent/zero UI.

**Issues:** [#73](https://github.com/YoungLionOrganization/LeoMiniGames/issues/73) — Validate typed overrides for essential theme tokens.

### 8.4 Validate nested surface structures

**Contract:** Validate nested surface structures. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Bound recursion, nodes, maps/lists, gradient stops and texture dimensions; reject cycles and unsupported required fields.

**Issues:** [#74](https://github.com/YoungLionOrganization/LeoMiniGames/issues/74) — Validate nested surface structure and complexity.

### 8.5 Confine theme assets

**Contract:** Confine theme assets. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Normalize references inside verified theme resource root; reject escape, external URL, arbitrary code and invalid font/image resources.

**Issues:** [#75](https://github.com/YoungLionOrganization/LeoMiniGames/issues/75) — Constrain theme asset references to package resources.

### 8.6 Provide contrast and high-contrast recovery

**Contract:** Provide contrast and high-contrast recovery. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Check essential foreground/background, focus and disabled roles; provide built-in/high-contrast recovery even if an external theme is broken.

**Issues:** [#76](https://github.com/YoungLionOrganization/LeoMiniGames/issues/76) — Provide contrast validation and high-contrast recovery.

### 8.7 Preview theme without global activation

**Contract:** Preview theme without global activation. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Render isolated preview and confirm/cancel; failures or restart leave old active ID; no gameplay values change.

**Issues:** [#77](https://github.com/YoungLionOrganization/LeoMiniGames/issues/77) — Add theme preview before global activation.

### 8.8 Recover interrupted theme update

**Contract:** Recover interrupted theme update. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Select exactly one committed version on restart; stage new hash and atomically switch active record; retain valid prior fallback.

**Issues:** [#28](https://github.com/YoungLionOrganization/LeoMiniGames/issues/28) — Interrupted updates can leave two versions with nondeterministic restart selection.

### 8.9 Complete semantic token coverage

**Contract:** Complete semantic token coverage. Preserve the parent contract and existing compatibility.

**Acceptance:** Audit hardcoded visual values in host/game pages, preserve gameplay rules separately, support Light/Dark/System as applicable and test palette/alias parity.

### 8.10 Qualify theme SDK and market UX

**Contract:** Qualify theme SDK and market UX. Preserve the parent contract and existing compatibility.

**Acceptance:** Validate canonical/legacy inert packages, search/filter/sort, empty/loading/error states, install/update/remove and local preview; keep examples and validator synchronized.

## 9.0 Input, viewport and accessibility

**Priority:** P1. **Ownership / inspection:** src/core/GameInput.cpp; src/core/GameViewport.cpp; qml/VirtualActionPad.qml; qml/VirtualJoystick.qml; qml/PressableSurface.qml; qml/ThemeIconButton.qml; tests/test_input_reentrancy.cpp.

Input ownership is source-specific and released on lifecycle/focus changes. Viewport accounts for every safe inset. Pointer, keyboard, touch and assistive interactions must work without platform-specific assumptions.

### 9.1 Track physical and virtual action ownership

**Contract:** Track physical and virtual action ownership. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Aggregate per-source presses and axes; releasing one source retains others; focus loss and retirement clear only owned inputs.

**Issues:** [#31](https://github.com/YoungLionOrganization/LeoMiniGames/issues/31) — Releasing one control source cancels another still-held source.

### 9.2 Reset virtual joystick when unavailable

**Contract:** Reset virtual joystick when unavailable. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Release axes on disable/hide/destroy, cancel, pointer loss and session replacement; avoid stuck motion.

**Issues:** [#90](https://github.com/YoungLionOrganization/LeoMiniGames/issues/90) — Release virtual joystick state when controls become unavailable.

### 9.3 Handle landscape and side safe areas

**Contract:** Handle landscape and side safe areas. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Apply all insets on rotation/cutouts and window changes; verify portrait/landscape, narrow and wide layouts on real devices.

**Issues:** [#32](https://github.com/YoungLionOrganization/LeoMiniGames/issues/32) — Landscape cutouts and side safe areas are ignored.

### 9.4 Make shared pressable controls keyboard operable

**Contract:** Make shared pressable controls keyboard operable. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Implement focus policy, visible focus, Enter/Space activation, disabled semantics and no double activation.

**Issues:** [#87](https://github.com/YoungLionOrganization/LeoMiniGames/issues/87) — Make shared pressable controls keyboard operable.

### 9.5 Expose localized accessible action names

**Contract:** Expose localized accessible action names. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Icon controls have meaningful translated names, roles and actions; assistive activation matches pointer behavior.

**Issues:** [#88](https://github.com/YoungLionOrganization/LeoMiniGames/issues/88) — Expose accessible actions and translated names for icon controls.

### 9.6 Cover RTL and large-text layouts

**Contract:** Cover RTL and large-text layouts. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Test mirrored navigation, long strings, large font scale, clipping, focus order and touch targets; avoid fixed geometry assumptions.

**Issues:** [#89](https://github.com/YoungLionOrganization/LeoMiniGames/issues/89) — Add right-to-left and large-text layout regression coverage.

### 9.7 Fix Chess Arena layout

**Contract:** Fix Chess Arena layout. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Reproduce reported Arch/CachyOS v0.7.5 issue; center board, allow right options collapse during play, retain accessible controls and responsive resizing.

**Issues:** [#13](https://github.com/YoungLionOrganization/LeoMiniGames/issues/13) — :.

### 9.8 Audit Minesweeper and all game layouts

**Contract:** Audit Minesweeper and all game layouts. Preserve the parent contract and existing compatibility.

**Acceptance:** Check board alignment, landscape portrait, scaling, overlays, input hints, keyboard and touch; preserve rules and legibility.

## 10.0 Audio, haptics and resource performance

**Priority:** P1. **Ownership / inspection:** src/core/AudioManager.cpp; src/core/AudioClip.cpp; src/core/GameAudio.cpp; src/core/Haptics.cpp; tests/test_audio.cpp; tools/validate_audio_deployment.py.

Host owns global audio settings; game audio is session scoped. Audio, images and engines use bounded caches. Optimize measured cost rather than adding permanent resource use.

### 10.1 Bound decoded audio memory

**Contract:** Bound decoded audio memory. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Use decoded byte/duration budgets and eviction, not clip count alone; repeated oversized clips fail safely.

**Issues:** [#53](https://github.com/YoungLionOrganization/LeoMiniGames/issues/53) — Enforce aggregate decoded audio memory budget.

### 10.2 Define repeated effect polyphony

**Contract:** Define repeated effect polyphony. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Choose bounded per-clip/global voices, retrigger/priority semantics and deterministic cleanup; test burst playback.

**Issues:** [#54](https://github.com/YoungLionOrganization/LeoMiniGames/issues/54) — Support overlapping repeated sound effects predictably.

### 10.3 Recover from output-device and audio interruptions

**Contract:** Recover from output-device and audio interruptions. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Observe supported device/backend changes, suspend/resume and focus; recreate route safely or report unavailable without stale callbacks.

**Issues:** [#55](https://github.com/YoungLionOrganization/LeoMiniGames/issues/55) — Handle audio device changes and backend interruptions.

### 10.4 Separate game mixer from global settings

**Contract:** Separate game mixer from global settings. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Expose per-game volume/mute within host limits; one game cannot change unrelated games or global preferences.

**Issues:** [#56](https://github.com/YoungLionOrganization/LeoMiniGames/issues/56) — Separate game mixer controls from host-wide settings.

### 10.5 Preserve audio/haptic lifecycle and cache identity

**Contract:** Preserve audio/haptic lifecycle and cache identity. Preserve the parent contract and existing compatibility.

**Acceptance:** Stop retired voices and timers, key caches by package/session identity, validate resource paths; unsupported haptics report unavailable.

### 10.6 Benchmark startup, memory and frame time

**Contract:** Benchmark startup, memory and frame time. Preserve the parent contract and existing compatibility.

**Acceptance:** Record cold/warm launch, catalog size, large theme and gameplay p50/p95 frame time, peak RSS and package size on representative low-end desktop/mobile hardware; agree budgets before gates.

### 10.7 Adopt adaptive resource lifetime policies

**Contract:** Adopt adaptive resource lifetime policies. Preserve the parent contract and existing compatibility.

**Acceptance:** Measure eager, lazy, unload and cache eviction tradeoffs; retain active resources, release inactive sessions and choose bounded strategy by device capability without changing save/game contracts.

## 11.0 Localization and developer SDK quality

**Priority:** P1. **Ownership / inspection:** src/core/GameI18n.cpp; src/core/LanguageManager.cpp; src/core/JsonTranslator.cpp; mod-sdk; theme-sdk; native-sdk; tools/validate_i18n.py; tests/test_sdk_examples.cpp; tests/test_sdk_tools.py.

Host and package translations use stable keys and safe fallbacks. SDK, schemas, examples and documentation are versioned together; every advertised service is exercised.

### 11.1 Validate C++ and QML translation coverage

**Contract:** Validate C++ and QML translation coverage. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Scan tr/qsTr and supported wrappers accurately, validate placeholders and locale catalogs; exceptions explicit; fail CI for missing required keys.

**Issues:** [#91](https://github.com/YoungLionOrganization/LeoMiniGames/issues/91) — Validate host C++ and QML translation coverage in CI.

### 11.2 Support locale-aware plural categories

**Contract:** Support locale-aware plural categories. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Use supported locale rules beyond one/other, define fallback and keep existing bundles valid; test representative categories.

**Issues:** [#47](https://github.com/YoungLionOrganization/LeoMiniGames/issues/47) — Support locale-aware plural categories.

### 11.3 Bound translation cache and malformed bundles

**Contract:** Bound translation cache and malformed bundles. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Limit aggregate cached locales/bytes, validate parse and types, report malformed bundle with safe fallback.

**Issues:** [#49](https://github.com/YoungLionOrganization/LeoMiniGames/issues/49) — Limit translation cache and surface malformed bundles.

### 11.4 Maintain SDK quickstarts and schemas

**Contract:** Maintain SDK quickstarts and schemas. Preserve the parent contract and existing compatibility.

**Acceptance:** Build legacy, modern, theme and compile-only native examples; validate host/manifest API, permission names, assets and platform constraints.

### 11.5 Keep translations and presentation data separated

**Contract:** Keep translations and presentation data separated. Preserve the parent contract and existing compatibility.

**Acceptance:** Use locale files and semantic keys; verify locale switch, interpolation, fallback, glyphs, RTL and pluralization without changing saved game IDs.

### 11.6 Design creator tooling and diagnostics

**Contract:** Design creator tooling and diagnostics. Preserve the parent contract and existing compatibility.

**Acceptance:** Provide offline package validation, inspect-only metadata, build instructions, API compatibility warnings and actionable error codes; never require network for local development.

## 12.0 Developer Lab, diagnostics and identity

**Priority:** P0. **Ownership / inspection:** src/core/DeveloperManager.cpp; src/core/PluginDiagnostics.cpp; src/core/GameLoggerFacade.cpp; src/core/CredentialStore.h; qml/DeveloperLabPage.qml; tests/test_developer_manager.cpp; tests/test_credential_order.cpp.

Developer authorization is a scoped, expiring server-backed session, not a permanent UI boolean. Diagnostics are bounded, session attributed and privacy-preserving.

### 12.1 Expire and revalidate developer authentication

**Contract:** Expire and revalidate developer authentication. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Validate expiry/rotation, logout and revoked credentials on publish-sensitive actions; cancel pending operations and never fall back to plaintext.

**Issues:** [#95](https://github.com/YoungLionOrganization/LeoMiniGames/issues/95) — Expire and revalidate developer authentication.

### 12.2 Prevent deferred RCC cleanup from retiring new import

**Contract:** Each import owns a unique cache path even for identical bytes. Unmount the old resource after successful close and queue deletion only for its captured file.

**Acceptance:** Use immutable generation/ownership tokens; reimport same ID while prior cleanup is queued and prove new mount remains valid.

**Issues:** [#29](https://github.com/YoungLionOrganization/LeoMiniGames/issues/29) — Deferred cleanup can retire a newly reimported RCC.

### 12.3 Isolate diagnostics by engine generation

**Contract:** External engine warnings are bound to the generation that registered them. Detach on unload before deferred destruction and stop the current warning batch on reentrant activation. The host engine remains connected.

**Acceptance:** Attach immutable game/session identity to each engine warning; retired engine must not log under replacement game.

**Issues:** [#50](https://github.com/YoungLionOrganization/LeoMiniGames/issues/50) — Isolate game diagnostics by engine generation.

### 12.4 Bound diagnostic bytes and redact private fields

**Contract:** Bound diagnostic bytes and redact private fields. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Enforce per-message and aggregate limits; redact tokens, private paths and personal data; preserve useful error codes.

**Issues:** [#51](https://github.com/YoungLionOrganization/LeoMiniGames/issues/51) — Bound diagnostics message bytes and redact private fields.

### 12.5 Rate-limit GUI-thread diagnostic writes

**Contract:** Coalesce consecutive matching diagnostics within a session and batch. Queue up to 64 records or 256 KiB of UTF-8 payload per batch. A 100 ms timer dispatches to one background writer with at most one pending batch. Report suppression totals and drain on normal shutdown.

**Acceptance:** Batch bounded writes off hot path where safe; coalesce repeated warnings and report dropped counts; preserve shutdown flush.

**Issues:** [#52](https://github.com/YoungLionOrganization/LeoMiniGames/issues/52) — Rate-limit diagnostic writes on the GUI thread.

### 12.6 Deliver opt-in crash/feedback flow

**Contract:** Deliver opt-in crash/feedback flow. Preserve the parent contract and existing compatibility.

**Acceptance:** Provide local report preview, redaction and export; submit only explicit user consent, avoid advertising/tracking, preserve offline functionality.

### 12.7 Define publisher review workflow

**Contract:** Define publisher review workflow. Preserve the parent contract and existing compatibility.

**Acceptance:** Separate account identity, package validation, reviewer decision, signing and publication audit; honor existing CLA, publisher terms and license policy.

## 13.0 Built-in games and content expansion

**Priority:** P1. **Ownership / inspection:** src/core/BuiltinGame.cpp; qml/GameHost.qml; qml/MinesweeperPage.qml; qml/GameRules.qml; tests/test_builtin_persistence.cpp; tests/test_game_runtime.cpp.

Games remain independently testable and theme-aware; rules and state do not depend on presentation or marketplace. Prefer content breadth with quality rather than hardcoding special cases in launcher.

### 13.1 Add deterministic built-in rule fixtures

**Contract:** Add deterministic built-in rule fixtures. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Inject seed/time, exercise invalid moves, wins/losses, scoring, undo where offered and save/restore; make failures reproducible.

**Issues:** [#94](https://github.com/YoungLionOrganization/LeoMiniGames/issues/94) — Add deterministic built-in game rule regression fixtures.

### 13.2 Update Minesweeper cells incrementally

**Contract:** Update Minesweeper cells incrementally. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Use changed-cell/model updates for flood and flags rather than full list reconstruction; compare deterministic outcomes and frame cost.

**Issues:** [#93](https://github.com/YoungLionOrganization/LeoMiniGames/issues/93) — Make Minesweeper board updates incremental.

### 13.3 Qualify existing six built-ins

**Contract:** Qualify existing six built-ins. Preserve the parent contract and existing compatibility.

**Acceptance:** Exercise XOX, Minesweeper, Blackjack, 2048, Memory Match and Reaction Tap for rules, restart, save, controls, audio, theme and accessibility.

### 13.4 Expand game library through SDK first

**Contract:** Expand game library through SDK first. Preserve the parent contract and existing compatibility.

**Acceptance:** Prioritize candidate puzzle, arcade, board/card and lightweight strategy games; require explicit scope, original/licensed assets and SDK examples; do not introduce new core API solely for one game without review.

### 13.5 Plan more advanced content and multiplayer

**Contract:** Plan more advanced content and multiplayer. Preserve the parent contract and existing compatibility.

**Acceptance:** Evaluate L2 data-driven RPG, tower defense, deck builders and optional networking; keep offline default, permissions and authoritative multiplayer design explicit; no release commitment.

## 14.0 Update service and installer lifecycle

**Priority:** P0. **Ownership / inspection:** src/core/UpdateService.cpp; installer; packaging; docs/UPDATES.md; tests/test_update_reentrancy.cpp; tests/test_linux_installer.py; tests/test_installer_scripts.js.

Updates select correct platform, ABI, channel and install format. Only supported Windows QtIFW installations use Maintenance Tool; other formats use native servicing routes. Failed updates preserve usable installation and saves.

### 14.1 Verify signed update metadata freshness

**Contract:** Verify signed update metadata freshness. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Define signed canonical metadata, expiry, monotonic version/channel policy, key rotation and rollback protection; test replay, wrong signer and stale responses.

**Issues:** [#83](https://github.com/YoungLionOrganization/LeoMiniGames/issues/83) — Verify signed update metadata freshness and provenance.

### 14.2 Provide package-manager-aware Linux updates

**Contract:** Provide package-manager-aware Linux updates. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Detect native DEB/RPM/Arch/Flatpak/portable/IFW without guessing from OS alone; display safe package-specific instructions and correct release link.

**Issues:** [#84](https://github.com/YoungLionOrganization/LeoMiniGames/issues/84) — Use package-manager-aware Linux update instructions.

### 14.3 Validate update metadata and request ownership

**Contract:** Validate update metadata and request ownership. Preserve the parent contract and existing compatibility.

**Acceptance:** Reject malformed SemVer, wrong channel, incompatible platform or unsafe URL; cancel superseded generations and prevent observer-driven stale resets.

### 14.4 Exercise QtIFW maintenance lifecycle

**Contract:** Exercise QtIFW maintenance lifecycle. Preserve the parent contract and existing compatibility.

**Acceptance:** Test clean install, occupied directory, update, repair, remove, cancelled/failed update and recovery; preserve user saves and correct summary.

### 14.5 Test portable and distro package servicing

**Contract:** Test portable and distro package servicing. Preserve the parent contract and existing compatibility.

**Acceptance:** Clean install, same-identity upgrade, reinstall and uninstall with preserved or explicitly removed data; distinguish Flatpak data boundaries and portable folders.

### 14.6 Reconcile published release metadata

**Contract:** Reconcile published release metadata. Preserve the parent contract and existing compatibility.

**Acceptance:** GitHub latest reports v0.7.5 published 2026-11-15, while README/RELEASES describe v0.7.4 latest or v0.7.5 development; reconcile documentation and candidate descriptor without republishing or changing versions automatically.

### 14.7 Validate download-to-update journey

**Contract:** Validate download-to-update journey. Preserve the parent contract and existing compatibility.

**Acceptance:** Check website selection, digest, installer launch, app version, feedback and follow-up update; distinguish live external evidence from source tests.

## 15.0 Cross-platform build and physical QA

**Priority:** P0. **Ownership / inspection:** CMakeLists.txt; BUILD_MATRIX.md; ANDROID_BUILD.md; .github/workflows/ci.yml; .github/workflows/qt-next.yml; .github/workflows/platform-qa.yml; tools/validate_platform_qa.py.

C++20/Qt 6.8 source floor and documented build matrix govern platform work. Build, emulator, package inspection and real device results are distinct. Unsupported targets must not be advertised as verified.

### 15.1 Retain C++20 and Qt 6.8 source floor

**Contract:** Retain C++20 and Qt 6.8 source floor. Keep documented baseline and runtime verification separate.

#### 15.1.1 Declare C++20 and Qt 6.8 source floor in CMake

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** CMakeLists.txt declares C++20 and Qt 6.8.

#### 15.1.2 Verify retain C++20 and Qt 6.8 source floor against current source

**Acceptance:** Keep CMake minimum and Qt compatibility conditionals; validate baseline and next Qt lanes before changing release kits.


### 15.2 Qualify Qt 6.12 and release kit migration

**Contract:** Qualify Qt 6.12 and release kit migration. Preserve the parent contract and existing compatibility.

**Acceptance:** Run Linux/Windows/macOS desktop next lane with legacy/API 0.7 fixtures; qualify Android and packaged runtime separately before raising minimum or release kit.

### 15.3 Resolve Android universal Maven 429

**Contract:** Resolve Android universal Maven 429. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Use bounded retries, approved mirrors/cache and pinned Gradle inputs; verify universal APK/AAB and each supported ABI without masking infrastructure failure.

**Issues:** [#18](https://github.com/YoungLionOrganization/LeoMiniGames/issues/18) — Universal APK release build exhausts Gradle retries on Maven HTTP 429.

### 15.4 Resolve Android catalog HTTPS HTTP 403

**Contract:** Resolve Android catalog HTTPS HTTP 403. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Reproduce x86 and x86_64 emulator request with certificate validation; distinguish CDN/backend authorization from TLS and client error; check both catalog endpoints and real devices.

**Issues:** [#17](https://github.com/YoungLionOrganization/LeoMiniGames/issues/17) — Catalog HTTPS probe returns HTTP 403 on both Intel ABIs.

### 15.5 Qualify physical Android ARM and low-memory devices

**Contract:** Qualify physical Android ARM and low-memory devices. Preserve the parent contract and existing compatibility.

**Acceptance:** Test reported startup regressions, native libraries/TLS, offline launch, saves, rotation, background, touch, audio and catalog on actual ARM hardware; record OS, ABI and exact digest.

### 15.6 Qualify Linux package matrix

**Contract:** Qualify Linux package matrix. Preserve the parent contract and existing compatibility.

**Acceptance:** Test Ubuntu/Debian/Fedora/Arch native and Flatpak x86_64/aarch64 where configured; include clean client launch, dependency closure and servicing; investigate ARM64 dependency failures.

### 15.7 Qualify Windows baseline/AVX2/ARM64

**Contract:** Qualify Windows baseline/AVX2/ARM64. Preserve the parent contract and existing compatibility.

**Acceptance:** Check correct CPU profile, Qt/MSVC runtime, clean install/upgrade and missing runtimes; no unsupported x86 claim.

### 15.8 Qualify macOS Intel/arm64/universal

**Contract:** Qualify macOS Intel/arm64/universal. Preserve the parent contract and existing compatibility.

**Acceptance:** Verify clean launch, Qt dependencies, codesign/notarization and Gatekeeper evidence separately; distinguish build from signed distribution.

### 15.9 Qualify iOS/iPadOS device and simulator

**Contract:** Qualify iOS/iPadOS device and simulator. Preserve the parent contract and existing compatibility.

**Acceptance:** Keep configured unsigned/device/simulator slices distinct, verify app family, signing, touch/lifecycle and real-device/store requirements before advertising installability.

### 15.10 Prepare HarmonyOS as experimental

**Contract:** Prepare HarmonyOS as experimental. Preserve the parent contract and existing compatibility.

**Acceptance:** Follow docs/roadmap/HARMONYOS.md; opt-in HAP toolchain, secure credentials, platform policy, signing, device smoke and updater mapping; no support claim before evidence.

### 15.11 Keep platform QA source/digest bound

**Contract:** Keep platform QA source/digest bound. Preserve the parent contract and existing compatibility.

**Acceptance:** Record source SHA, artifact name/hash, device/OS/ABI, test steps and observed outcome; missing rows remain untested; require exact candidate rerun.

## 16.0 Release engineering and package repository

**Priority:** P0. **Ownership / inspection:** release/release.json; release/assets.json; .github/workflows/build-artifacts.yml; .github/workflows/publish-release.yml; .github/workflows/distribute-release.yml; tools/validate_distribution.py; tests/test_distribution.py.

Release candidate binds source, build environment, artifact identity and validation. The guarded publication workflow is separate from building; no automatic publication or destructive cleanup.

### 16.1 Preserve protected manual publication

**Contract:** Preserve protected manual publication. Keep documented baseline and runtime verification separate.

#### 16.1.1 Document protected manual release policy

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** RELEASES.md documents guarded manual policy.

#### 16.1.2 Verify preserve protected manual publication against current source

**Acceptance:** Use separate build and publish validation workflow, authorized publisher and protected environment; do not tag/publish merely because docs or CI passed.


### 16.2 Pin release build environment inputs

**Contract:** Pin release build environment inputs. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Record immutable images/toolchain versions, dependency locks and checksums; compare reproducible output where possible and disclose nondeterministic inputs.

**Issues:** [#96](https://github.com/YoungLionOrganization/LeoMiniGames/issues/96) — Pin and record release build environment inputs.

### 16.3 Verify clean native repository clients

**Contract:** Verify clean native repository clients. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Test fresh APT/RPM/Pacman/other configured clients: metadata signature, dependency resolution, install/upgrade and removal against exact published snapshot.

**Issues:** [#97](https://github.com/YoungLionOrganization/LeoMiniGames/issues/97) — Verify native repository snapshots from clean client installs.

### 16.4 Generate independent SBOM and provenance

**Contract:** Generate independent SBOM and provenance. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Produce per-artifact SBOM and signed/attested source/build identity with verification instructions; distinguish transfer hash from independent attestation.

**Issues:** [#98](https://github.com/YoungLionOrganization/LeoMiniGames/issues/98) — Add independent provenance attestations and SBOMs for releases.

### 16.5 Validate update archive sizes and integrity

**Contract:** Validate update archive sizes and integrity. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Compare declared size to actual archive, independently verify strong digest and metadata binding; legacy SHA-1 compatibility cannot replace SHA-256.

**Issues:** [#99](https://github.com/YoungLionOrganization/LeoMiniGames/issues/99) — Validate update repository declared archive sizes and independent integrity.

### 16.6 Unblock Snap channel publication

**Contract:** Unblock Snap channel publication. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Resolve KDE SDK dependency issue and verify channel/store identity with clean snap install; no public publish without authorization.

**Issues:** [#19](https://github.com/YoungLionOrganization/LeoMiniGames/issues/19) — KDE SDK installation failure blocks Snap channel publication.

### 16.7 Unblock OBS source publication

**Contract:** Unblock OBS source publication. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Verify external OBS project/package and permissions, build source recipe and install output; report missing operator setup separately.

**Issues:** [#20](https://github.com/YoungLionOrganization/LeoMiniGames/issues/20) — Missing OBS package prevents source publication.

### 16.8 Optimize shared package storage

**Contract:** Optimize shared package storage. Preserve the parent contract and existing compatibility.

**Acceptance:** Measure bytes/request/egress and repeated artifacts at packages.younglion.xyz; evaluate content-addressed deduplication, immutable cache, shared dependency layers and retention policy.

### 16.9 Design safe Worker/R2 migration

**Contract:** Design safe Worker/R2 migration. Preserve the parent contract and existing compatibility.

**Acceptance:** Verify exact digest, length, old URLs, signed metadata, range requests and client behavior before switching origin; retain old copy until rollback and retention are approved.

### 16.10 Keep artifact and release identity atomic

**Contract:** Keep artifact and release identity atomic. Preserve the parent contract and existing compatibility.

**Acceptance:** Validate version, tag, release notes, manifest, package IDs, hashes and target matrix before promotion; preserve prior releases; report source-only fixes separately.

### 16.11 Define storage and distribution budgets

**Contract:** Define storage and distribution budgets. Preserve the parent contract and existing compatibility.

**Acceptance:** Measure compressed and installed size per ABI and platform, quota/egress, duplicate bytes and cache hit rate; optimize without breaking native clients or signatures.

### 16.12 Qualify official store readiness

**Contract:** Qualify official store readiness. Preserve the parent contract and existing compatibility.

**Acceptance:** Check platform policies, package identity, licensing, signing, privacy disclosure and assets; F-Droid eligibility remains separate under actual license; January 2027 earliest historical store target, not promised date.

## 17.0 Website, catalog backend and service ownership

**Priority:** P0. **Ownership / inspection:** deployment/backend-hotfix-v1.0.2; docs/CATALOG_RUNTIME_FIX.md; .github/workflows/catalog-runtime.yml; src/core/TlsRuntime.cpp; src/core/NetworkSafety.h; tests/test_tls_runtime.cpp.

The client, website, developer portal, catalog/API and package CDN have separate deployment and ownership boundaries. Local repository changes do not prove live deployment; source availability and official distribution policies remain authoritative.

### 17.1 Establish legacy PHP backend ownership

**Contract:** Establish legacy PHP backend ownership. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** Inventory deployed versions, operators and endpoints; compare historical v0.4 snapshot with current service; classify maintained vs archival and prevent accidental deployment.

**Issues:** [#100](https://github.com/YoungLionOrganization/LeoMiniGames/issues/100) — Establish ownership and deployment status of legacy PHP backend.

### 17.2 Verify publication authentication and audit lifecycle

**Contract:** Verify publication authentication and audit lifecycle. Resolve the linked issue's requirements against current source; do not infer completion from issue status.

**Acceptance:** If backend maintained, replace shared publisher token with scoped identity, expiry, revocation and audit records; validate authorization server-side, not client-only.

**Issues:** [#101](https://github.com/YoungLionOrganization/LeoMiniGames/issues/101) — Verify publication authentication and audit lifecycle for maintained backend.

### 17.3 Verify live catalog and developer portal availability

**Contract:** Verify live catalog and developer portal availability. Preserve the parent contract and existing compatibility.

**Acceptance:** Test production /api/v1 endpoints, mods/themes pagination, developer auth and updates with valid TLS; record HTTP status and deployment revision without leaking secrets.

### 17.4 Validate backend schema and transport

**Contract:** Validate backend schema and transport. Preserve the parent contract and existing compatibility.

**Acceptance:** Bound request/upstream response size, enforce HTTPS/proxy trust and short-lived sessions; negative tests for invalid credentials, untrusted redirects and stale tokens.

### 17.5 Audit website download and content parity

**Contract:** Audit website download and content parity. Preserve the parent contract and existing compatibility.

**Acceptance:** Check responsive download selector, version/ABI links, HTML/JS consistency, SEO metadata, legal/privacy and feedback paths; verify deployed output separately.

### 17.6 Define monitoring and incident response

**Contract:** Define monitoring and incident response. Preserve the parent contract and existing compatibility.

**Acceptance:** Use redacted health checks, error budgets and runbooks for CDN/API, dependency failures and rollback; no invasive telemetry or cross-user data exposure.

## 18.0 Future YLSpec / YLPlugin / YLPkg integration

**Priority:** P2. **Ownership / inspection:** docs/roadmap/NEXT_PATCHES.md; src/core/RccPackageInspector.cpp; src/core/PackageCompatibility.h; schemas.

These are distinct proposed contracts: YLSpec inert metadata/profile, YLPlugin execution container, YLPkg installation/dependency manager. None is required to run current raw RCC.

### 18.1 Specify inert inspection adapter

**Contract:** Specify inert inspection adapter. Preserve the parent contract and existing compatibility.

**Acceptance:** Return bounded metadata, host target, required features and payload identity without loading code; unknown required features fail closed.

### 18.2 Define wrapped RCC compatibility

**Contract:** Define wrapped RCC compatibility. Preserve the parent contract and existing compatibility.

**Acceptance:** Use existing inspector and scoped services for RCC payload; compare raw vs wrapped fixture behavior and preserve current associations.

### 18.3 Define multi-host entrypoint selection

**Contract:** Define multi-host entrypoint selection. Preserve the parent contract and existing compatibility.

**Acceptance:** Select only matching host/API/profile; reject ambiguous/unknown required entries and record chosen runtime.

### 18.4 Version permission registry

**Contract:** Version permission registry. Preserve the parent contract and existing compatibility.

**Acceptance:** Define host-owned permission names and decimal numeric IDs, canonical parsing and unknown required semantics; metadata never grants Official/Verified/L3 trust.

### 18.5 Review compression/encryption/container limits

**Contract:** Review compression/encryption/container limits. Preserve the parent contract and existing compatibility.

**Acceptance:** Approve format and threat model separately; bound expanded bytes and key handling, preserve signatures, rollback and identity; paid/encrypted content never bypasses trust.

### 18.6 Specify optional dependency delivery

**Contract:** Specify optional dependency delivery. Preserve the parent contract and existing compatibility.

**Acceptance:** YLPkg may install optional engine/API/SDK with version constraints, integrity, transaction and rollback; do not make it mandatory for existing YLPlugin/raw RCC execution.

### 18.7 Gate future public associations

**Contract:** Gate future public associations. Preserve the parent contract and existing compatibility.

**Acceptance:** Do not advertise container support until spec approved, compatibility/negative fixtures pass and SDK/docs/market schema agree.

## 19.0 Future visual assets and platform expansion

**Priority:** P2. **Ownership / inspection:** docs/roadmap/PIXEL_FORMATS.md; docs/roadmap/HARMONYOS.md; src/core/GameResources.cpp; qml/ThemeSurface.qml.

.ylpix is a proposed palette-based still image; .ylpxm is a proposed reusable visual model. Both are inert visual assets, not code, trust or install permissions. Existing PNG/SVG/RCC remain supported.

### 19.1 Finalize .ylpix wire decisions

**Contract:** Finalize .ylpix wire decisions. Preserve the parent contract and existing compatibility.

**Acceptance:** Approve depth/count encoding, byte/bit order, dimensions, palette, single-color and tail-bit rules; absence of magic is not identity.

### 19.2 Finalize .ylpxm model decisions

**Contract:** Finalize .ylpxm model decisions. Preserve the parent contract and existing compatibility.

**Acceptance:** Define shared metadata/resources, representation IDs, optional vs required features, references, deterministic numerical/render semantics and cycle rules.

### 19.3 Implement bounded inert decoder only after spec approval

**Contract:** Implement bounded inert decoder only after spec approval. Preserve the parent contract and existing compatibility.

**Acceptance:** Check dimensions, pixels, palette, expansion, dependency depth and allocation before decoding; reject overflow, truncation, cycles and out-of-range indices.

### 19.4 Qualify pixel fixtures and performance

**Contract:** Qualify pixel fixtures and performance. Preserve the parent contract and existing compatibility.

**Acceptance:** Compare exact pixel output and transparency; benchmark CPU/RAM/frame costs on desktop/mobile; avoid replacing existing PNG/SVG or forcing new dependencies.

### 19.5 Evaluate web and additional OS targets

**Contract:** Evaluate web and additional OS targets. Preserve the parent contract and existing compatibility.

**Acceptance:** Treat WebAssembly/other targets as exploratory: assess Qt platform limitations, storage, input, audio, network, package/native restrictions and licensing; only advertise after evidence.

## 20.0 Product milestones and creator ecosystem

**Priority:** P2. **Ownership / inspection:** README.md; LICENSING.md; docs/DEVELOPER_LICENSING.md; docs/YOUNGLION_DEVELOPER_PUBLISHER_TERMS_1.0.md; docs/roadmap/NEXT_PATCHES.md.

Reliability and backward compatibility precede commercial or store expansion. Preserve ad-free experience, user-controlled data and independent extensions. Future business models are design candidates, not approved payment changes.

### 20.1 Keep ad-free core product

**Contract:** Keep ad-free core product. Preserve the parent contract and existing compatibility.

**Acceptance:** No ads, forced tracking, pay-to-win or loot-box mechanics; free core and offline game access remain independent of optional creator services.

### 20.2 Prepare creator marketplace lifecycle

**Contract:** Prepare creator marketplace lifecycle. Preserve the parent contract and existing compatibility.

**Acceptance:** Define submission, validation, review, signing, listing, moderation, update/removal and dispute/revocation policy; separate author rights and distribution approval.

### 20.3 Evaluate optional premium content and supporter model

**Contract:** Evaluate optional premium content and supporter model. Preserve the parent contract and existing compatibility.

**Acceptance:** Evaluate paid game/DLC, cosmetic themes, voluntary supporter/founder/tips and transparent creator revenue share; require explicit pricing/legal/privacy and payment approval before implementation.

### 20.4 Define v0.8 feature scope

**Contract:** Define v0.8 feature scope. Preserve the parent contract and existing compatibility.

**Acceptance:** Save Transfer and scoped reliability improvements are planned; approve new public capabilities, compatibility/migration and tests before assigning release.

### 20.5 Define beta, RC and 1.0 gates

**Contract:** Define beta, RC and 1.0 gates. Preserve the parent contract and existing compatibility.

**Acceptance:** Require critical data-loss/security/startup/installer blockers resolved, stable SDK/compatibility, quality content, documented untested targets and owner-approved publication; dates remain conditional.

### 20.6 Define optional later service tiers

**Contract:** Define optional later service tiers. Preserve the parent contract and existing compatibility.

**Acceptance:** Treat Leo+/Publisher Pro and multiplayer services as exploratory; no subscription/payments or server dependency without owner approval and offline/compatibility analysis.

## 21.0 Verification, governance and agent workflow

**Priority:** P0. **Ownership / inspection:** AGENTS.md; tests/CMakeLists.txt; tools/validate_project.py; tools/validate_documentation.py; tools/source_guard.py; SECURITY.md; CONTRIBUTING.md; LICENSING.md.

Stable numbered requirements and exact line ranges are the implementation contract. An issue report is not proof of a bug on current source, and a merged PR is not a verified release.

### 21.1 Maintain stable IDs and architecture links

**Contract:** Maintain stable IDs and architecture links. Preserve the parent contract and existing compatibility.

**Acceptance:** Select smallest leaf, read preamble/ancestor/prerequisites, never renumber, regenerate exact line ranges and check roadmap references before commit.

### 21.2 Preserve owner atomic commit and license policy

**Contract:** Preserve owner atomic commit and license policy. Keep documented baseline and runtime verification separate.

#### 21.2.1 Document atomic commit and source-available licensing policy

**Acceptance:** The cited baseline source declares the narrow contract. This is documentation/configuration evidence only, not an executed runtime test.

**Baseline evidence (documentation/configuration only):** AGENTS.md and LICENSING.md document policy.

#### 21.2.2 Verify preserve owner atomic commit and license policy against current source

**Acceptance:** Use English Conventional Commits, review diff and preserve source-available/CLA/official distribution restrictions; keep unrelated changes separate.


### 21.3 Map every open issue to a brief

**Contract:** Map every open issue to a brief. Preserve the parent contract and existing compatibility.

**Acceptance:** Reconcile issue list at each planning refresh, link numbers, record changed/closed issues and retain requirement IDs; do not close issues from documentation alone.

### 21.4 Require evidence for checkbox completion

**Contract:** Require evidence for checkbox completion. Preserve the parent contract and existing compatibility.

**Acceptance:** Record exact source revision, source path, test/fixture, environment and observed result; partial work becomes child briefs; parents checked only after all children.

### 21.5 Add sanitizer/fuzz/static gates

**Contract:** Add sanitizer/fuzz/static gates. Preserve the parent contract and existing compatibility.

**Acceptance:** Run ASan/UBSan where supported, RCC fuzz, qmllint and source/translation/schema validators; fix root causes, retain reproducible logs and avoid suppressing failing checks.

### 21.6 Separate platform and release evidence

**Contract:** Separate platform and release evidence. Preserve the parent contract and existing compatibility.

**Acceptance:** Record source tests, package build, emulator, physical device, live backend and independent attestation separately; do not infer one from another.

### 21.7 Maintain milestone dependency and evidence review

**Contract:** Maintain milestone dependency and evidence review. Preserve the parent contract and existing compatibility.

**Acceptance:** Prioritize P0 reliability/security, then P1 UX/content, P2 future designs; report blockers and independent review; no release without owner authorization and existing gates.
