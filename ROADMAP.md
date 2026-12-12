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
  - [ ] 1.1 Load a supported API 0.7 fixture — [Architecture L54–L58](ARCHITECTURE.md#L54-L58)
  - [ ] 1.2 Reject an incompatible fixture without displacing the installed version — [Architecture L60–L64](ARCHITECTURE.md#L60-L64)
  - [x] 1.3 Preserve rcc-v1 and additive manifests — baseline: docs/PLUGIN_FORMAT.md documents the contract — [Architecture L66–L72](ARCHITECTURE.md#L66-L72)
  - [ ] 1.4 Prevent registry ID collisions — [#35](https://github.com/YoungLionOrganization/LeoMiniGames/issues/35) — [Architecture L74–L80](ARCHITECTURE.md#L74-L80)
  - [ ] 1.5 Consume bounded catalog pagination — [#33](https://github.com/YoungLionOrganization/LeoMiniGames/issues/33) — [Architecture L82–L88](ARCHITECTURE.md#L82-L88)
  - [ ] 1.6 Separate installed and remote metadata — [Architecture L90–L94](ARCHITECTURE.md#L90-L94)
  - [ ] 1.7 Centralize SemVer and capability negotiation — [Architecture L96–L100](ARCHITECTURE.md#L96-L100)
  - [ ] 1.8 Refresh library without restart — [Architecture L102–L106](ARCHITECTURE.md#L102-L106)

### 2. Installed trust and provenance (P0)

- [ ] 2.0 Installed trust and provenance — [Architecture L108–L112](ARCHITECTURE.md#L108-L112)
  - [ ] 2.1 Reopen trusted installation and compare saved provenance — [Architecture L114–L118](ARCHITECTURE.md#L114-L118)
  - [ ] 2.2 Prevent mutable catalog labels from elevating installed trust — [Architecture L120–L124](ARCHITECTURE.md#L120-L124)
  - [ ] 2.3 Verify independent publisher signatures — [#68](https://github.com/YoungLionOrganization/LeoMiniGames/issues/68) — [Architecture L126–L132](ARCHITECTURE.md#L126-L132)
  - [ ] 2.4 Separate compatibility, authenticity, and review — [Architecture L134–L138](ARCHITECTURE.md#L134-L138)
  - [ ] 2.5 Freeze authorization and revocation semantics — [Architecture L140–L144](ARCHITECTURE.md#L140-L144)

### 3. Session recovery and lifecycle (P0)

- [ ] 3.0 Session recovery and lifecycle — [Architecture L146–L150](ARCHITECTURE.md#L146-L150)
  - [ ] 3.1 Resume built-in session after a cold start — [Architecture L152–L156](ARCHITECTURE.md#L152-L156)
  - [ ] 3.2 Open a damaged save without harming other games — [Architecture L158–L162](ARCHITECTURE.md#L158-L162)
  - [ ] 3.3 Scope SDK ownership to the session generation — [#57](https://github.com/YoungLionOrganization/LeoMiniGames/issues/57) — [Architecture L164–L170](ARCHITECTURE.md#L164-L170)
  - [ ] 3.4 Define session teardown ordering — [Architecture L172–L176](ARCHITECTURE.md#L172-L176)
  - [ ] 3.5 Handle suspend, resume and background — [Architecture L178–L182](ARCHITECTURE.md#L178-L182)
  - [ ] 3.6 Keep lifecycle reentrancy regression fixtures — [Architecture L184–L188](ARCHITECTURE.md#L184-L188)

### 4. Save, settings and durable storage (P0)

- [ ] 4.0 Save, settings and durable storage — [Architecture L190–L194](ARCHITECTURE.md#L190-L194)
  - [x] 4.1 Preserve LMGSAVE framing and backup contract — baseline: docs/SAVE_SYSTEM.md describes framing and atomic backup — [Architecture L196–L202](ARCHITECTURE.md#L196-L202)
  - [ ] 4.2 Confine portable save slot identity — [#82](https://github.com/YoungLionOrganization/LeoMiniGames/issues/82) — [Architecture L204–L210](ARCHITECTURE.md#L204-L210)
  - [ ] 4.3 Enforce aggregate save quotas — [#78](https://github.com/YoungLionOrganization/LeoMiniGames/issues/78) — [Architecture L212–L218](ARCHITECTURE.md#L212-L218)
  - [ ] 4.4 Bound in-memory value complexity — [#79](https://github.com/YoungLionOrganization/LeoMiniGames/issues/79) — [Architecture L220–L226](ARCHITECTURE.md#L220-L226)
  - [ ] 4.5 Deliver user-controlled backup and restore — [#81](https://github.com/YoungLionOrganization/LeoMiniGames/issues/81) — [Architecture L228–L234](ARCHITECTURE.md#L228-L234)
  - [ ] 4.6 Validate migrations before committing — [Architecture L236–L240](ARCHITECTURE.md#L236-L240)
  - [ ] 4.7 Enforce settings schema at write time — [#42](https://github.com/YoungLionOrganization/LeoMiniGames/issues/42) — [Architecture L242–L248](ARCHITECTURE.md#L242-L248)
  - [ ] 4.8 Bound per-game settings storage — [#43](https://github.com/YoungLionOrganization/LeoMiniGames/issues/43) — [Architecture L250–L256](ARCHITECTURE.md#L250-L256)
  - [ ] 4.9 Report durable settings commit failures — [#44](https://github.com/YoungLionOrganization/LeoMiniGames/issues/44) — [Architecture L258–L264](ARCHITECTURE.md#L258-L264)
  - [ ] 4.10 Report statistics and achievement durability — [#24](https://github.com/YoungLionOrganization/LeoMiniGames/issues/24) — [Architecture L266–L272](ARCHITECTURE.md#L266-L272)
  - [ ] 4.11 Validate lock, disk full and crash recovery — [Architecture L274–L278](ARCHITECTURE.md#L274-L278)
  - [ ] 4.12 Separate saves, settings and credentials — [Architecture L280–L284](ARCHITECTURE.md#L280-L284)

### 5. Package installation and RCC safety (P0)

- [ ] 5.0 Package installation and RCC safety — [Architecture L286–L290](ARCHITECTURE.md#L286-L290)
  - [ ] 5.1 Recover corrupt or missing installed index — [#26](https://github.com/YoungLionOrganization/LeoMiniGames/issues/26) — [Architecture L292–L298](ARCHITECTURE.md#L292-L298)
  - [ ] 5.2 Recover interrupted same-version reinstall — [#27](https://github.com/YoungLionOrganization/LeoMiniGames/issues/27) — [Architecture L300–L306](ARCHITECTURE.md#L300-L306)
  - [ ] 5.3 Limit RCC expanded resource bytes — [#62](https://github.com/YoungLionOrganization/LeoMiniGames/issues/62) — [Architecture L308–L314](ARCHITECTURE.md#L308-L314)
  - [ ] 5.4 Fuzz RCC and manifest inspection — [#63](https://github.com/YoungLionOrganization/LeoMiniGames/issues/63) — [Architecture L316–L322](ARCHITECTURE.md#L316-L322)
  - [ ] 5.5 Preserve previous RCC import on validation failure — [#64](https://github.com/YoungLionOrganization/LeoMiniGames/issues/64) — [Architecture L324–L330](ARCHITECTURE.md#L324-L330)
  - [ ] 5.6 Cancel package downloads — [#65](https://github.com/YoungLionOrganization/LeoMiniGames/issues/65) — [Architecture L332–L338](ARCHITECTURE.md#L332-L338)
  - [ ] 5.7 Bound aggregate download resources — [#66](https://github.com/YoungLionOrganization/LeoMiniGames/issues/66) — [Architecture L340–L346](ARCHITECTURE.md#L340-L346)
  - [ ] 5.8 Constrain package redirects — [#67](https://github.com/YoungLionOrganization/LeoMiniGames/issues/67) — [Architecture L348–L354](ARCHITECTURE.md#L348-L354)
  - [ ] 5.9 Bind tickets to catalog identity — [Architecture L356–L360](ARCHITECTURE.md#L356-L360)
  - [ ] 5.10 Validate mount namespace and removal — [Architecture L362–L366](ARCHITECTURE.md#L362-L366)
  - [ ] 5.11 Document install/reinstall/remove state machine — [Architecture L368–L372](ARCHITECTURE.md#L368-L372)

### 6. Runtime isolation and SDK execution (P0)

- [ ] 6.0 Runtime isolation and SDK execution — [Architecture L374–L378](ARCHITECTURE.md#L374-L378)
  - [x] 6.1 Document and enforce L1/L2/L3 capability boundaries — baseline: docs/PLUGIN_LEVELS.md and docs/PLUGIN_FORMAT.md define levels — [Architecture L380–L386](ARCHITECTURE.md#L380-L386)
  - [ ] 6.2 Define enforceable external QML isolation — [#58](https://github.com/YoungLionOrganization/LeoMiniGames/issues/58) — [Architecture L388–L394](ARCHITECTURE.md#L388-L394)
  - [ ] 6.3 Scope external network permissions — [#59](https://github.com/YoungLionOrganization/LeoMiniGames/issues/59) — [Architecture L396–L402](ARCHITECTURE.md#L396-L402)
  - [ ] 6.4 Bound game network resources — [#60](https://github.com/YoungLionOrganization/LeoMiniGames/issues/60) — [Architecture L404–L410](ARCHITECTURE.md#L404-L410)
  - [ ] 6.5 Bound external component startup — [#61](https://github.com/YoungLionOrganization/LeoMiniGames/issues/61) — [Architecture L412–L418](ARCHITECTURE.md#L412-L418)
  - [ ] 6.6 Define deterministic simulation services — [Architecture L420–L424](ARCHITECTURE.md#L420-L424)
  - [ ] 6.7 Maintain legacy and modern compatibility adapters — [Architecture L426–L430](ARCHITECTURE.md#L426-L430)
  - [ ] 6.8 Version public SDK service contracts — [Architecture L432–L436](ARCHITECTURE.md#L432-L436)
  - [ ] 6.9 Design process-isolated runtime migration — [Architecture L438–L442](ARCHITECTURE.md#L438-L442)

### 7. Trusted native plugin ABI (P0)

- [ ] 7.0 Trusted native plugin ABI — [Architecture L444–L448](ARCHITECTURE.md#L444-L448)
  - [x] 7.1 Keep native ABI separate from QML API — baseline: docs/TRUSTED_NATIVE.md records current API and snapshot rules — [Architecture L450–L456](ARCHITECTURE.md#L450-L456)
  - [ ] 7.2 Bind verified bytes to loaded library — [#71](https://github.com/YoungLionOrganization/LeoMiniGames/issues/71) — [Architecture L458–L464](ARCHITECTURE.md#L458-L464)
  - [ ] 7.3 Provide safe mode after native startup failure — [#70](https://github.com/YoungLionOrganization/LeoMiniGames/issues/70) — [Architecture L466–L472](ARCHITECTURE.md#L466-L472)
  - [ ] 7.4 Validate native binary ABI before activation — [#69](https://github.com/YoungLionOrganization/LeoMiniGames/issues/69) — [Architecture L474–L480](ARCHITECTURE.md#L474-L480)
  - [ ] 7.5 Keep native authorization platform-specific — [Architecture L482–L486](ARCHITECTURE.md#L482-L486)
  - [ ] 7.6 Design signed native trust snapshots — [Architecture L488–L492](ARCHITECTURE.md#L488-L492)

### 8. Theme engine and marketplace (P1)

- [ ] 8.0 Theme engine and marketplace — [Architecture L494–L498](ARCHITECTURE.md#L494-L498)
  - [x] 8.1 Preserve theme contract and one active theme — baseline: docs/THEMING.md defines data-only, one-active and semantic aliases — [Architecture L500–L506](ARCHITECTURE.md#L500-L506)
  - [ ] 8.2 Cache resolved tokens by revision — [#72](https://github.com/YoungLionOrganization/LeoMiniGames/issues/72) — [Architecture L508–L514](ARCHITECTURE.md#L508-L514)
  - [ ] 8.3 Validate essential typed overrides — [#73](https://github.com/YoungLionOrganization/LeoMiniGames/issues/73) — [Architecture L516–L522](ARCHITECTURE.md#L516-L522)
  - [ ] 8.4 Validate nested surface structures — [#74](https://github.com/YoungLionOrganization/LeoMiniGames/issues/74) — [Architecture L524–L530](ARCHITECTURE.md#L524-L530)
  - [ ] 8.5 Confine theme assets — [#75](https://github.com/YoungLionOrganization/LeoMiniGames/issues/75) — [Architecture L532–L538](ARCHITECTURE.md#L532-L538)
  - [ ] 8.6 Provide contrast and high-contrast recovery — [#76](https://github.com/YoungLionOrganization/LeoMiniGames/issues/76) — [Architecture L540–L546](ARCHITECTURE.md#L540-L546)
  - [ ] 8.7 Preview theme without global activation — [#77](https://github.com/YoungLionOrganization/LeoMiniGames/issues/77) — [Architecture L548–L554](ARCHITECTURE.md#L548-L554)
  - [ ] 8.8 Recover interrupted theme update — [#28](https://github.com/YoungLionOrganization/LeoMiniGames/issues/28) — [Architecture L556–L562](ARCHITECTURE.md#L556-L562)
  - [ ] 8.9 Complete semantic token coverage — [Architecture L564–L568](ARCHITECTURE.md#L564-L568)
  - [ ] 8.10 Qualify theme SDK and market UX — [Architecture L570–L574](ARCHITECTURE.md#L570-L574)

### 9. Input, viewport and accessibility (P1)

- [ ] 9.0 Input, viewport and accessibility — [Architecture L576–L580](ARCHITECTURE.md#L576-L580)
  - [ ] 9.1 Track physical and virtual action ownership — [#31](https://github.com/YoungLionOrganization/LeoMiniGames/issues/31) — [Architecture L582–L588](ARCHITECTURE.md#L582-L588)
  - [ ] 9.2 Reset virtual joystick when unavailable — [#90](https://github.com/YoungLionOrganization/LeoMiniGames/issues/90) — [Architecture L590–L596](ARCHITECTURE.md#L590-L596)
  - [ ] 9.3 Handle landscape and side safe areas — [#32](https://github.com/YoungLionOrganization/LeoMiniGames/issues/32) — [Architecture L598–L604](ARCHITECTURE.md#L598-L604)
  - [ ] 9.4 Make shared pressable controls keyboard operable — [#87](https://github.com/YoungLionOrganization/LeoMiniGames/issues/87) — [Architecture L606–L612](ARCHITECTURE.md#L606-L612)
  - [ ] 9.5 Expose localized accessible action names — [#88](https://github.com/YoungLionOrganization/LeoMiniGames/issues/88) — [Architecture L614–L620](ARCHITECTURE.md#L614-L620)
  - [ ] 9.6 Cover RTL and large-text layouts — [#89](https://github.com/YoungLionOrganization/LeoMiniGames/issues/89) — [Architecture L622–L628](ARCHITECTURE.md#L622-L628)
  - [ ] 9.7 Fix Chess Arena layout — [#13](https://github.com/YoungLionOrganization/LeoMiniGames/issues/13) — [Architecture L630–L636](ARCHITECTURE.md#L630-L636)
  - [ ] 9.8 Audit Minesweeper and all game layouts — [Architecture L638–L642](ARCHITECTURE.md#L638-L642)

### 10. Audio, haptics and resource performance (P1)

- [ ] 10.0 Audio, haptics and resource performance — [Architecture L644–L648](ARCHITECTURE.md#L644-L648)
  - [ ] 10.1 Bound decoded audio memory — [#53](https://github.com/YoungLionOrganization/LeoMiniGames/issues/53) — [Architecture L650–L656](ARCHITECTURE.md#L650-L656)
  - [ ] 10.2 Define repeated effect polyphony — [#54](https://github.com/YoungLionOrganization/LeoMiniGames/issues/54) — [Architecture L658–L664](ARCHITECTURE.md#L658-L664)
  - [ ] 10.3 Recover from output-device and audio interruptions — [#55](https://github.com/YoungLionOrganization/LeoMiniGames/issues/55) — [Architecture L666–L672](ARCHITECTURE.md#L666-L672)
  - [ ] 10.4 Separate game mixer from global settings — [#56](https://github.com/YoungLionOrganization/LeoMiniGames/issues/56) — [Architecture L674–L680](ARCHITECTURE.md#L674-L680)
  - [ ] 10.5 Preserve audio/haptic lifecycle and cache identity — [Architecture L682–L686](ARCHITECTURE.md#L682-L686)
  - [ ] 10.6 Benchmark startup, memory and frame time — [Architecture L688–L692](ARCHITECTURE.md#L688-L692)
  - [ ] 10.7 Adopt adaptive resource lifetime policies — [Architecture L694–L698](ARCHITECTURE.md#L694-L698)

### 11. Localization and developer SDK quality (P1)

- [ ] 11.0 Localization and developer SDK quality — [Architecture L700–L704](ARCHITECTURE.md#L700-L704)
  - [ ] 11.1 Validate C++ and QML translation coverage — [#91](https://github.com/YoungLionOrganization/LeoMiniGames/issues/91) — [Architecture L706–L712](ARCHITECTURE.md#L706-L712)
  - [ ] 11.2 Support locale-aware plural categories — [#47](https://github.com/YoungLionOrganization/LeoMiniGames/issues/47) — [Architecture L714–L720](ARCHITECTURE.md#L714-L720)
  - [ ] 11.3 Bound translation cache and malformed bundles — [#49](https://github.com/YoungLionOrganization/LeoMiniGames/issues/49) — [Architecture L722–L728](ARCHITECTURE.md#L722-L728)
  - [ ] 11.4 Maintain SDK quickstarts and schemas — [Architecture L730–L734](ARCHITECTURE.md#L730-L734)
  - [ ] 11.5 Keep translations and presentation data separated — [Architecture L736–L740](ARCHITECTURE.md#L736-L740)
  - [ ] 11.6 Design creator tooling and diagnostics — [Architecture L742–L746](ARCHITECTURE.md#L742-L746)

### 12. Developer Lab, diagnostics and identity (P0)

- [ ] 12.0 Developer Lab, diagnostics and identity — [Architecture L748–L752](ARCHITECTURE.md#L748-L752)
  - [ ] 12.1 Expire and revalidate developer authentication — [#95](https://github.com/YoungLionOrganization/LeoMiniGames/issues/95) — [Architecture L754–L760](ARCHITECTURE.md#L754-L760)
  - [ ] 12.2 Prevent deferred RCC cleanup from retiring new import — [#29](https://github.com/YoungLionOrganization/LeoMiniGames/issues/29) — [Architecture L762–L768](ARCHITECTURE.md#L762-L768)
  - [ ] 12.3 Isolate diagnostics by engine generation — [#50](https://github.com/YoungLionOrganization/LeoMiniGames/issues/50) — [Architecture L770–L776](ARCHITECTURE.md#L770-L776)
  - [ ] 12.4 Bound diagnostic bytes and redact private fields — [#51](https://github.com/YoungLionOrganization/LeoMiniGames/issues/51) — [Architecture L778–L784](ARCHITECTURE.md#L778-L784)
  - [ ] 12.5 Rate-limit GUI-thread diagnostic writes — [#52](https://github.com/YoungLionOrganization/LeoMiniGames/issues/52) — [Architecture L786–L792](ARCHITECTURE.md#L786-L792)
  - [ ] 12.6 Deliver opt-in crash/feedback flow — [Architecture L794–L798](ARCHITECTURE.md#L794-L798)
  - [ ] 12.7 Define publisher review workflow — [Architecture L800–L804](ARCHITECTURE.md#L800-L804)

### 13. Built-in games and content expansion (P1)

- [ ] 13.0 Built-in games and content expansion — [Architecture L806–L810](ARCHITECTURE.md#L806-L810)
  - [ ] 13.1 Add deterministic built-in rule fixtures — [#94](https://github.com/YoungLionOrganization/LeoMiniGames/issues/94) — [Architecture L812–L818](ARCHITECTURE.md#L812-L818)
  - [ ] 13.2 Update Minesweeper cells incrementally — [#93](https://github.com/YoungLionOrganization/LeoMiniGames/issues/93) — [Architecture L820–L826](ARCHITECTURE.md#L820-L826)
  - [ ] 13.3 Qualify existing six built-ins — [Architecture L828–L832](ARCHITECTURE.md#L828-L832)
  - [ ] 13.4 Expand game library through SDK first — [Architecture L834–L838](ARCHITECTURE.md#L834-L838)
  - [ ] 13.5 Plan more advanced content and multiplayer — [Architecture L840–L844](ARCHITECTURE.md#L840-L844)

### 14. Update service and installer lifecycle (P0)

- [ ] 14.0 Update service and installer lifecycle — [Architecture L846–L850](ARCHITECTURE.md#L846-L850)
  - [ ] 14.1 Verify signed update metadata freshness — [#83](https://github.com/YoungLionOrganization/LeoMiniGames/issues/83) — [Architecture L852–L858](ARCHITECTURE.md#L852-L858)
  - [ ] 14.2 Provide package-manager-aware Linux updates — [#84](https://github.com/YoungLionOrganization/LeoMiniGames/issues/84) — [Architecture L860–L866](ARCHITECTURE.md#L860-L866)
  - [ ] 14.3 Validate update metadata and request ownership — [Architecture L868–L872](ARCHITECTURE.md#L868-L872)
  - [ ] 14.4 Exercise QtIFW maintenance lifecycle — [Architecture L874–L878](ARCHITECTURE.md#L874-L878)
  - [ ] 14.5 Test portable and distro package servicing — [Architecture L880–L884](ARCHITECTURE.md#L880-L884)
  - [ ] 14.6 Reconcile published release metadata — [Architecture L886–L890](ARCHITECTURE.md#L886-L890)
  - [ ] 14.7 Validate download-to-update journey — [Architecture L892–L896](ARCHITECTURE.md#L892-L896)

### 15. Cross-platform build and physical QA (P0)

- [ ] 15.0 Cross-platform build and physical QA — [Architecture L898–L902](ARCHITECTURE.md#L898-L902)
  - [x] 15.1 Retain C++20 and Qt 6.8 source floor — baseline: CMakeLists.txt declares C++20 and Qt 6.8 — [Architecture L904–L910](ARCHITECTURE.md#L904-L910)
  - [ ] 15.2 Qualify Qt 6.12 and release kit migration — [Architecture L912–L916](ARCHITECTURE.md#L912-L916)
  - [ ] 15.3 Resolve Android universal Maven 429 — [#18](https://github.com/YoungLionOrganization/LeoMiniGames/issues/18) — [Architecture L918–L924](ARCHITECTURE.md#L918-L924)
  - [ ] 15.4 Resolve Android catalog HTTPS HTTP 403 — [#17](https://github.com/YoungLionOrganization/LeoMiniGames/issues/17) — [Architecture L926–L932](ARCHITECTURE.md#L926-L932)
  - [ ] 15.5 Qualify physical Android ARM and low-memory devices — [Architecture L934–L938](ARCHITECTURE.md#L934-L938)
  - [ ] 15.6 Qualify Linux package matrix — [Architecture L940–L944](ARCHITECTURE.md#L940-L944)
  - [ ] 15.7 Qualify Windows baseline/AVX2/ARM64 — [Architecture L946–L950](ARCHITECTURE.md#L946-L950)
  - [ ] 15.8 Qualify macOS Intel/arm64/universal — [Architecture L952–L956](ARCHITECTURE.md#L952-L956)
  - [ ] 15.9 Qualify iOS/iPadOS device and simulator — [Architecture L958–L962](ARCHITECTURE.md#L958-L962)
  - [ ] 15.10 Prepare HarmonyOS as experimental — [Architecture L964–L968](ARCHITECTURE.md#L964-L968)
  - [ ] 15.11 Keep platform QA source/digest bound — [Architecture L970–L974](ARCHITECTURE.md#L970-L974)

### 16. Release engineering and package repository (P0)

- [ ] 16.0 Release engineering and package repository — [Architecture L976–L980](ARCHITECTURE.md#L976-L980)
  - [x] 16.1 Preserve protected manual publication — baseline: RELEASES.md documents guarded manual policy — [Architecture L982–L988](ARCHITECTURE.md#L982-L988)
  - [ ] 16.2 Pin release build environment inputs — [#96](https://github.com/YoungLionOrganization/LeoMiniGames/issues/96) — [Architecture L990–L996](ARCHITECTURE.md#L990-L996)
  - [ ] 16.3 Verify clean native repository clients — [#97](https://github.com/YoungLionOrganization/LeoMiniGames/issues/97) — [Architecture L998–L1004](ARCHITECTURE.md#L998-L1004)
  - [ ] 16.4 Generate independent SBOM and provenance — [#98](https://github.com/YoungLionOrganization/LeoMiniGames/issues/98) — [Architecture L1006–L1012](ARCHITECTURE.md#L1006-L1012)
  - [ ] 16.5 Validate update archive sizes and integrity — [#99](https://github.com/YoungLionOrganization/LeoMiniGames/issues/99) — [Architecture L1014–L1020](ARCHITECTURE.md#L1014-L1020)
  - [ ] 16.6 Unblock Snap channel publication — [#19](https://github.com/YoungLionOrganization/LeoMiniGames/issues/19) — [Architecture L1022–L1028](ARCHITECTURE.md#L1022-L1028)
  - [ ] 16.7 Unblock OBS source publication — [#20](https://github.com/YoungLionOrganization/LeoMiniGames/issues/20) — [Architecture L1030–L1036](ARCHITECTURE.md#L1030-L1036)
  - [ ] 16.8 Optimize shared package storage — [Architecture L1038–L1042](ARCHITECTURE.md#L1038-L1042)
  - [ ] 16.9 Design safe Worker/R2 migration — [Architecture L1044–L1048](ARCHITECTURE.md#L1044-L1048)
  - [ ] 16.10 Keep artifact and release identity atomic — [Architecture L1050–L1054](ARCHITECTURE.md#L1050-L1054)
  - [ ] 16.11 Define storage and distribution budgets — [Architecture L1056–L1060](ARCHITECTURE.md#L1056-L1060)
  - [ ] 16.12 Qualify official store readiness — [Architecture L1062–L1066](ARCHITECTURE.md#L1062-L1066)

### 17. Website, catalog backend and service ownership (P0)

- [ ] 17.0 Website, catalog backend and service ownership — [Architecture L1068–L1072](ARCHITECTURE.md#L1068-L1072)
  - [ ] 17.1 Establish legacy PHP backend ownership — [#100](https://github.com/YoungLionOrganization/LeoMiniGames/issues/100) — [Architecture L1074–L1080](ARCHITECTURE.md#L1074-L1080)
  - [ ] 17.2 Verify publication authentication and audit lifecycle — [#101](https://github.com/YoungLionOrganization/LeoMiniGames/issues/101) — [Architecture L1082–L1088](ARCHITECTURE.md#L1082-L1088)
  - [ ] 17.3 Verify live catalog and developer portal availability — [Architecture L1090–L1094](ARCHITECTURE.md#L1090-L1094)
  - [ ] 17.4 Validate backend schema and transport — [Architecture L1096–L1100](ARCHITECTURE.md#L1096-L1100)
  - [ ] 17.5 Audit website download and content parity — [Architecture L1102–L1106](ARCHITECTURE.md#L1102-L1106)
  - [ ] 17.6 Define monitoring and incident response — [Architecture L1108–L1112](ARCHITECTURE.md#L1108-L1112)

### 18. Future YLSpec / YLPlugin / YLPkg integration (P2)

- [ ] 18.0 Future YLSpec / YLPlugin / YLPkg integration — [Architecture L1114–L1118](ARCHITECTURE.md#L1114-L1118)
  - [ ] 18.1 Specify inert inspection adapter — [Architecture L1120–L1124](ARCHITECTURE.md#L1120-L1124)
  - [ ] 18.2 Define wrapped RCC compatibility — [Architecture L1126–L1130](ARCHITECTURE.md#L1126-L1130)
  - [ ] 18.3 Define multi-host entrypoint selection — [Architecture L1132–L1136](ARCHITECTURE.md#L1132-L1136)
  - [ ] 18.4 Version permission registry — [Architecture L1138–L1142](ARCHITECTURE.md#L1138-L1142)
  - [ ] 18.5 Review compression/encryption/container limits — [Architecture L1144–L1148](ARCHITECTURE.md#L1144-L1148)
  - [ ] 18.6 Specify optional dependency delivery — [Architecture L1150–L1154](ARCHITECTURE.md#L1150-L1154)
  - [ ] 18.7 Gate future public associations — [Architecture L1156–L1160](ARCHITECTURE.md#L1156-L1160)

### 19. Future visual assets and platform expansion (P2)

- [ ] 19.0 Future visual assets and platform expansion — [Architecture L1162–L1166](ARCHITECTURE.md#L1162-L1166)
  - [ ] 19.1 Finalize .ylpix wire decisions — [Architecture L1168–L1172](ARCHITECTURE.md#L1168-L1172)
  - [ ] 19.2 Finalize .ylpxm model decisions — [Architecture L1174–L1178](ARCHITECTURE.md#L1174-L1178)
  - [ ] 19.3 Implement bounded inert decoder only after spec approval — [Architecture L1180–L1184](ARCHITECTURE.md#L1180-L1184)
  - [ ] 19.4 Qualify pixel fixtures and performance — [Architecture L1186–L1190](ARCHITECTURE.md#L1186-L1190)
  - [ ] 19.5 Evaluate web and additional OS targets — [Architecture L1192–L1196](ARCHITECTURE.md#L1192-L1196)

### 20. Product milestones and creator ecosystem (P2)

- [ ] 20.0 Product milestones and creator ecosystem — [Architecture L1198–L1202](ARCHITECTURE.md#L1198-L1202)
  - [ ] 20.1 Keep ad-free core product — [Architecture L1204–L1208](ARCHITECTURE.md#L1204-L1208)
  - [ ] 20.2 Prepare creator marketplace lifecycle — [Architecture L1210–L1214](ARCHITECTURE.md#L1210-L1214)
  - [ ] 20.3 Evaluate optional premium content and supporter model — [Architecture L1216–L1220](ARCHITECTURE.md#L1216-L1220)
  - [ ] 20.4 Define v0.8 feature scope — [Architecture L1222–L1226](ARCHITECTURE.md#L1222-L1226)
  - [ ] 20.5 Define beta, RC and 1.0 gates — [Architecture L1228–L1232](ARCHITECTURE.md#L1228-L1232)
  - [ ] 20.6 Define optional later service tiers — [Architecture L1234–L1238](ARCHITECTURE.md#L1234-L1238)

### 21. Verification, governance and agent workflow (P0)

- [ ] 21.0 Verification, governance and agent workflow — [Architecture L1240–L1244](ARCHITECTURE.md#L1240-L1244)
  - [ ] 21.1 Maintain stable IDs and architecture links — [Architecture L1246–L1250](ARCHITECTURE.md#L1246-L1250)
  - [x] 21.2 Preserve owner atomic commit and license policy — baseline: AGENTS.md and LICENSING.md document policy — [Architecture L1252–L1258](ARCHITECTURE.md#L1252-L1258)
  - [ ] 21.3 Map every open issue to a brief — [Architecture L1260–L1264](ARCHITECTURE.md#L1260-L1264)
  - [ ] 21.4 Require evidence for checkbox completion — [Architecture L1266–L1270](ARCHITECTURE.md#L1266-L1270)
  - [ ] 21.5 Add sanitizer/fuzz/static gates — [Architecture L1272–L1276](ARCHITECTURE.md#L1272-L1276)
  - [ ] 21.6 Separate platform and release evidence — [Architecture L1278–L1282](ARCHITECTURE.md#L1278-L1282)
  - [ ] 21.7 Maintain milestone dependency and evidence review — [Architecture L1284–L1288](ARCHITECTURE.md#L1284-L1288)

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
