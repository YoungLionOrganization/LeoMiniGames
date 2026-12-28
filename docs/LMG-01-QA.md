# LMG-01 stabilization evidence

## Android startup

At c7c46803ec4623eccbbf82f2f638d4c7f093903f, [main CI](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50983283826) produced the following results. The comparison run 49625470373 returned GitHub HTTP 404 for the run and jobs. Its original failure remains unverified.

| APK | Emulator | Job | Observation |
|---|---|---|---|
| x86 | API 28 Google APIs x86, Pixel 2 | 157396574090 | ELF checks passed. Process survived launch. Encrypted catalog request returned HTTP 403. |
| x86_64 | API 35 Google APIs x86_64, Pixel 2 | 157396574066 | ELF checks passed. Process survived launch. Encrypted catalog request returned HTTP 403. |
| Universal | API 35 Google APIs x86_64, Pixel 2 | 157396573867 | [Artifact 17516703852](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50983283826/artifacts/17516703852) shows cold launch OK, PID 2792 and encrypted LiteSpeed HTTP 403. The host also received 403. |
| armeabi-v7a and arm64-v8a | Build only | 157396574064 and 157396574067 | Both passed. No ARM device result. |

Both Intel hosts also received HTTP 403. Track catalog availability under #17 separately from Maven rate limits under #18. A surviving process alone does not demonstrate interaction.

### Reproduction

At d27d225c32bdafbd63b6df0c7c6db384058eb12b, run the LeoMiniGames CI Android jobs on clean English AVDs. The workflow signs the inspected APK for smoke testing. Run `bash tools/ci/run_android_emulator_smoke.sh path/to/smoke.apk ABI` for each of x86, x86_64 and universal. Compare the installed input hash, API and ABI files, launch log and PID. The test taps Settings at its reported bounds, requires the app's Back control, then checks PID continuity and crash logs before the separate TLS launch. Inspect library.xml and settings.xml on failure. Strict HTTP and release checks remain enabled.

On Debian 13 x86_64, `python3 tests/test_ci_scripts.py` passed 31 tests including a simulated live but frozen app which previously passed. Qt 6.8.2 qmlcachegen compiled SettingsPage.qml. These are local checks. See the subsequent emulator results below.

### First interactive run

[Run 51125264650](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/51125264650) on f5d5a3057b9cbe2f41c488b5344a1125003df11a passed both ARM builds (157883208499 and 157883208659). For the emulator matrix, compare apk-sha256.txt, device-api.txt, library.xml, settings.xml, both PID files and the separate TLS logs in each artifact.

| APK and API | Artifact | Smoke APK SHA-256 | Result |
|---|---|---|---|
| x86 API 28 | 17580129171 | df5ddf5b8a9e729c3da87f4760b0a4ca2b25933ffaf5e5f01d077ab3a198ba90 | Settings tap exposed Back, PID 4660 unchanged. Encrypted Apache HTTP 503. |
| x86_64 API 35 | 17578735194 | 605992e7261445162c8438c17c7a746cc546859fb4f8f5ff6561bf6b0d6235e7 | Same transition, PID 2718 unchanged. Encrypted Apache HTTP 503. |
| Universal API 35 | 17579151162 | 10cbba5322f1f6d5049ea8fd344d005dfe1e23f1641879c81bb989936d88f844 | Cold launch OK, PID 2573. Only three Android container nodes. No Settings control. The app TLS test was never reached. |

The universal emulator added navigation overlays at 18:07:45.452 and reported a window relaunch at 18:07:45.774 during Qt startup. The effect on the empty view is a hypothesis. Commit 77cbede waits for stable system overlays before launching on API 35. The mock ADB test originally observed no sampling. It now checks delayed stabilization and rejects continuous changes. A frozen app still fails. At e2ba6f6 all 34 CI script tests passed locally. Repeat on Android emulators before drawing a conclusion. All three host probes returned HTTP 503 with successful TLS verification. No catalog policy was relaxed.

## Session and player checks

On Debian 13 x86_64 with GCC and Qt 6.8.2, direct builds on main 585d72d passed native startup interruption and recovery (#135), developer expiry (23 assertions, #136), save safety (390, #171), game services (119, #172 and #174), built-in persistence (112) and lifecycle (56).

Local integration only: start at 585d72d and merge in order 954d648, 6406ab9, aa6ee0f, 71c7c3d, 249175f, f5d5a30, 2ac86a8, 6c146d7 and 224ee95. Tree 48e8b119f2ca4d78459c23bc674ba7284859c5d4 passed the following direct builds. Reproduce with an out-of-tree test build and the matching CTest names.

- native_startup_recovery, developer_auth_races (23), lifecycle_reentrancy (70 including nested checkpoints, #156), builtin_state_persistence (116 including invalid times, #170), game_services_regressions (119), save_safety (390) and external_engine_session (916) passed. The disk-full warning is injected.
- registry_collision (#175) rejected the reserved XOX ID before download and commit. library_refresh and mod_recovery (#176) passed delisting, replacement and recovery of two offline packages. Offscreen ModCard checks disabled Open and Update during a conflict while keeping Remove available. A delisted installed entry retained Open and Remove without Reinstall.
- viewport_insets (#178) passed simulated rotation. In an offscreen GameHost harness a 915-wide preview with a 44-unit cutout preserved width 871 on either side. Physical rotation remains unverified. Chess Arena source is absent from this checkout, so #13 remains open.
- theme_package_identity (#180) passed 66 assertions including a damaged selected package and a single usable built-in fallback.
- On 6c146d7, host_audio_compatibility (#179) passed 46 assertions without a sink and five times with a private PulseAudio null sink using Qt Multimedia 6.8.2 and FFmpeg. After closing paused music the second game's player decoded PCM from its own package.
- On c7c4680, [Debian 13 x86_64](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50983283826/job/157404846583) passed install and reinstall, six GUI sessions, codecs and separate PulseAudio capture (30,560 and 30,626 audible samples). Uninstall preserved user data. Repeat against the delivered revision.

These local results do not establish integration on main. The joint tree also passed 33 CI script tests including simulated Ubuntu package operations (#173), 51 validate_v070 checks, source guard and documentation checks.

### API 35 install timing

[Run 51404809734](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/51404809734) tested fb8dc584d2796a4f38e904f2e55e6615117326ac. Both ARM builds passed. The API 35 overlay samples were collected before installation.

| APK and API | Artifact | Smoke APK SHA-256 | Interaction |
|---|---|---|---|
| x86 API 28 | 17695296869 | 9902a9df707b192139fd2a387c0465c5d73add991a5550b7d1daa9eed5a9caa4 | Settings to Back, PID 4709 unchanged |
| x86_64 API 35 | 17696170538 | b1d6ff29240362744fb41b94b77d4b049860734ee4349d852dcfd208a1413ea0 | PID 3013 alive, three empty container nodes, no Settings |
| Universal API 35 | 17693819974 | 1482435fef4c3e83e59041e1d9f0ff5686570b381818f8b4cea5679514399acd | Settings to Back, PID 2965 unchanged |

On x86_64, the fourth sample already listed the navigation and dynamic palette overlays. ActivityThread still added them to the newly installed app at 18:43:51.711, after Qt started at 18:43:51.541. WindowManager reported a relaunch at 18:43:52.098. This time the universal APK interacted successfully on the same AVD configuration. All host probes and the two APK probes that reached the catalog received HTTP 503.

At bbc3b1776cb951a07fbc0c33e90ec184f720ca38 the API 35 wait runs between installation and the first launch. The new ordering check first observed zero samples after installation. All 34 local CI script tests passed after the change. The device hypothesis still requires an emulator rerun. Keep the single cold launch, tap, PID, crash and catalog assertions intact.

### Integrated checks on f5b71ac

After merging #156 and #170 into main, direct GCC and Qt 6.8.2 builds on f5b71ac9674d563e4b2bdfacfae532a040043772 passed native startup recovery, 23 developer session checks, 70 lifecycle checks, 116 built-in persistence checks, 390 save checks, 119 game service checks and 908 external session checks. [Debian 13 x86_64 clean runtime](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/51407867395/job/158852028939) passed six sessions and codec checks after install and reinstall, with 27,778 and 31,000 audible samples in separate PulseAudio captures. Uninstall retained user data.

### Catalog availability and layout follow-up (LMG-01)

On 2026-12-28, before changing the client, the release user agent on the Linux
host received HTTP 200 and JSON from both production endpoints. Replay with
`bash tools/ci/catalog_http_diagnostic.sh` for HTTP metadata, then run
`QT_QPA_PLATFORM=offscreen build/LeoMiniGames --tls-smoke-test` at 9c04115 or
later for both first pages. A direct Linux Qt 6.8.2 build of the probe at
9c04115 verified both responses (19 mods and 15 themes in the catalog).
Earlier encrypted 403 responses also affected the runner host. This isolates
the refusal to HTTP handling after TLS. Identifying a specific rule requires
the hosting provider's request logs. Keep #17 open for device verification.

Run `python3 tests/test_ci_scripts.py -k verified_catalog_denial`. The former
PR policy returned zero on the LiteSpeed 403 fixture. Both PR and main must
reject it. Retain launch, interaction and TLS logs separately. A successful
offline launch cannot establish catalog availability.

For #13, the production mods catalog and its download ticket agreed on
`chess_arena` 2.6.7, 1208903 bytes, SHA-256
`6de479b1412d4990493af2eff3f50f5553f5215bf596207ff4b602915c6ef44d`.
Run the Linux host with `--smoke-test`, `LMG_SMOKE_MOD_RCC` pointing to the
verified package, `LMG_SMOKE_ONLY_MOD=1`, a fresh `LMG_SMOKE_OUTPUT` and
`LMG_SMOKE_SIZE` set to each size. In the Debian offscreen software renderer
the session opened and closed at 1280x720 and 640x360. The wide board center
was approximately x=327 instead of 640. The setup column stayed visible.
The narrow board was horizontally centered but extended below the viewport.
The package owns this layout in ChessView.qml. This does not verify the
original Arch/CachyOS environment or a fixed catalog build.
