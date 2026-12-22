# LMG-01 stabilization evidence

## Android startup

At c7c46803ec4623eccbbf82f2f638d4c7f093903f, [main CI](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/50983283826) produced the following results. The comparison run 49625470373 returned GitHub HTTP 404 for the run and jobs. Its original failure remains unverified.

| APK | Emulator | Job | Observation |
|---|---|---|---|
| x86 | API 28 Google APIs x86, Pixel 2 | 157396574090 | ELF checks passed. Process survived launch. Encrypted catalog request returned HTTP 403. |
| x86_64 | API 35 Google APIs x86_64, Pixel 2 | 157396574066 | ELF checks passed. Process survived launch. Encrypted catalog request returned HTTP 403. |
| Universal | API 35 Google APIs x86_64, Pixel 2 | 157396573867 | Build passed. The combined launch and catalog step failed. Full job log unavailable, cause unconfirmed. |
| armeabi-v7a and arm64-v8a | Build only | 157396574064 and 157396574067 | Both passed. No ARM device result. |

Both Intel hosts also received HTTP 403. Track catalog availability under #17 separately from Maven rate limits under #18. A surviving process alone does not demonstrate interaction.

### Reproduction

At d27d225c32bdafbd63b6df0c7c6db384058eb12b, run the LeoMiniGames CI Android jobs on clean English AVDs. The workflow signs the inspected APK for smoke testing. Run `bash tools/ci/run_android_emulator_smoke.sh path/to/smoke.apk ABI` for each of x86, x86_64 and universal. Compare the installed input hash, API and ABI files, launch log and PID. The test taps Settings at its reported bounds, requires the app's Back control, then checks PID continuity and crash logs before the separate TLS launch. Inspect library.xml and settings.xml on failure. Strict HTTP and release checks remain enabled.

On Debian 13 x86_64, `python3 tests/test_ci_scripts.py` passed 31 tests including a simulated live but frozen app which previously passed. Qt 6.8.2 qmlcachegen compiled SettingsPage.qml. These are local checks. Emulator verification of the transition remains pending.
