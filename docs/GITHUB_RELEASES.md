# GitHub Releases and release operator guide

This document describes the release pipeline. [v0.7.5 was published on 15 November 2026](https://github.com/YoungLionOrganization/LeoMiniGames/releases/tag/v0.7.5) with 39 public assets. Always read the intended version from `release/release.json`. The pipeline is intentionally manual at the publication boundary, but asset collection, validation and GitHub Release publication are automated after the maintainer selects publish mode and approves the protected environment.

## Pipeline overview

| Workflow | Trigger | Purpose | Publishes a Release? |
| --- | --- | --- | --- |
| `ci.yml` | push / PR / manual | Static validation plus cross-platform compile/test coverage | No |
| `build-artifacts.yml` | manual | Builds the canonical version artifacts, `release-assets` and QtIFW `update-repositories` | No |
| `platform-qa.yml` | manual | Validates/uploads actual candidate device/platform evidence | No |
| `qt-next.yml` | PR / manual | Qt 6.12 desktop compatibility build and CTest on GitHub | No |
| `publish-release.yml` | manual | Validates release gates; in publish mode creates and publishes the GitHub Release | Yes, only in `publish` mode |

Release metadata comes from `release/release.json`. The public asset contract comes from `release/assets.json`. Authorized release publishers come from `release/authorized_publishers.json`.

## Before starting

Confirm all of the following:

- the intended release commit is the current `main` HEAD;
- `CMakeLists.txt`, `release/release.json`, installer package/config metadata and release notes agree on the version;
- `release/release.json` points to the intended tag and release notes;
- the `release` GitHub Environment exists if approval is required;
- the operator is listed in `release/authorized_publishers.json`;
- Android signing secrets are configured when signed Android artifacts are required.

For v0.7.3 the authorized publisher is `Cavanshirpro`.

## Step 1 — get the exact `main` SHA green

Push the final release source to `main` and wait for **LeoMiniGames CI** to finish successfully. Do not publish from an older green run: `Publish Release` checks the exact workflow SHA against the current `main` HEAD.

If `main` changes later, the release gates must be rerun for the new SHA.

## Step 2 — run Build Release Artifacts

Open:

**GitHub → LeoMiniGames → Actions → Build Release Artifacts → Run workflow**

Select branch **main** and run it. The workflow does not ask for a version input; `LMG_VERSION`, CMake and `release/release.json` are checked against one another.

Wait until the whole workflow is green. In addition to per-platform artifacts it must produce:

- `release-assets`
- `update-repositories`
- `update-manifest` (internal SHA-256 file inventory bound to the build commit and version)
- `release-manifest` (a small internal JSON file with the candidate SHA, package sizes and SHA-256 values)

The collection and publication runners need 7-Zip. The QtIFW size totals include each advertised archive's SHA-1 sidecar in both totals. Verify expanded bytes with 7-Zip test mode, without installing the package. Both publication checks use the separate inventory from the selected build run. This detects changes after collection. It does not attest to the builder's identity or replace package signatures. Older runs without the inventory require a fresh build.

`release-assets` is the only artifact set used for public GitHub Release upload. The current allowlist expects 39 public files, including Arch, Debian, Fedora, Flatpak and Linux user installers. Files such as `*.aab`, `*.sha256`, `*-unsigned.zip`, `*-Legal.zip`, `Updates.xml` and repository metadata are intentionally not public Release assets.

## Automated evidence and optional manual platform QA

For v0.7.3, the maintainer authorizes publication from successful GitHub tests with explicit device-test limitations. Preflight verifies source SHA, version, target, package names and digests in all three Windows servicing reports and all three macOS package reports. The same evidence is verified again before publication. Release descriptions include the build URL, tested environments and limitations before the checksums.

Linux install/reinstall/uninstall and builtin-launch tests run in the artifact pipeline. Android x86/x86_64/universal emulator checks include certificate-validated HTTPS. Android ARM hardware, signed iOS/iPadOS devices, physical touch/haptics/audio and keychain persistence are not qualified by those runs. macOS packages are ad-hoc signed, without Developer ID notarization; a universal package is launched only on the runner architecture. Do not describe these outputs as fully device-qualified.

`qa_run_id` is optional. Leave it blank to use verified automated evidence with these disclosures. When actual additional 25-target manual evidence is available, record it with `release/platform-qa.template.json`, the candidate SHA and tested artifact digests, then run **Record candidate platform QA**. The template starts failed; never mark an untested row passing.

Download only the `release-manifest` artifact to prepare a pending report without downloading the complete package set:

```sh
python tools/release/prepare_platform_qa.py _release-manifest.json --build-run RUN_ID --output platform-qa.pending.json
```

Use the successful build's actual numeric run ID. The tool checks the exact public asset names, sizes, digests and source SHA. It fills candidate hashes and clears all test results; it cannot create a passing QA report. Existing output files are never overwritten. Review the environment and source-bound evidence for each target before entering its real results. Apple mobile developer outputs require their separate artifact digests because they are outside the public manifest.

In Publish Release provide `build_run_id` to select the exact successful artifact build. If `qa_run_id` is supplied, all manual report fields and package digests must pass the strict validator before draft creation. Binary reuse is limited to an identical source tree or the workflow's explicit publisher/contract file allowlist; arbitrary documentation or application changes require a fresh build.

## Step 3 — validate the release gates

Open:

**Actions → Publish Release → Run workflow**

Choose:

- Branch: **main**
- `mode`: **validate**

Run the workflow. `Release preflight` must pass. In this mode the job named **Publish approved release** is expected to show **Skipped**. That is deliberate because the workflow contains:

```yaml
if: ${{ inputs.mode == 'publish' }}
```

Validation mode does not create a tag, draft or public release. It proves that the exact-SHA CI/build runs, release assets, update repositories and duplicate guards are ready.

## Step 4 — publish

Run **Publish Release** again, but this time choose:

- Branch: **main**
- `mode`: **publish**

The preflight reruns. After it passes, **Publish approved release** starts. If the `release` Environment has required reviewers, GitHub changes that job to a waiting state.

On the workflow run page:

1. click **Review deployments**;
2. select the `release` environment;
3. optionally add a comment;
4. click **Approve and deploy**.

If the same maintainer is supposed to approve their own release, repository environment policy must not block self-review. Check **Settings → Environments → release** and ensure the required-reviewer/self-review configuration matches the intended policy.

## What publish mode does

After approval, the workflow:

1. verifies that `main` still points to the exact preflight SHA;
2. rechecks the authorized publisher and duplicate tag/release guards;
3. downloads the already validated release assets, rechecks the automated package evidence and prepares mandatory device-test disclosures;
4. creates the GitHub Release as a **draft**;
5. uploads the entire validated public asset set;
6. compares remote Release asset names against the validated local set;
7. publishes the QtIFW Windows repository to the `updates` branch under the configured track;
8. makes the draft public only after those checks succeed.

For stable v0.7.3, the Windows update repository is published below:

```text
stable/windows/x86_64
stable/windows/x86_64-AVX2
stable/windows/ARM64
```

Preview releases use the corresponding `preview/windows/...` paths. These are QtIFW Maintenance Tool repositories for Windows. Other platforms use the backend update check and download their public release assets, without an `updates` branch repository.

If the GitHub Release publication step fails after the update repository was pushed, the workflow attempts to roll the `updates` branch back to its previous state.

## Why "Publish approved release" may look stuck or skipped

### It says Skipped

You launched `Publish Release` with `mode=validate`. Nothing is wrong. Start a new run with `mode=publish`.

This is exactly what happened in **Publish Release #1** on 2026-09-22: `Release preflight` succeeded, while `Publish approved release` was skipped because the run was validation-only.

### It says Waiting / Awaiting approval

The protected `release` Environment is waiting for a reviewer. Use **Review deployments → release → Approve and deploy**.

### It fails with "main advanced after preflight"

Someone pushed to `main` while the release waited for approval. This is fail-closed behavior. Run CI and Build Release Artifacts for the new `main` SHA, then rerun Publish Release.

### It fails because a tag or public release already exists

A real tag or already-public release remains immutable and is a hard stop. A **draft** with the same tag is different: the workflow now recovers it when it targets the current exact SHA, or deletes/replaces it when it is a stale draft from an older pre-release SHA. Do not manually overwrite an already-public release.

### No successful exact-SHA workflow is found

The current `main` SHA does not have a successful required CI or Build Release Artifacts run. Run the missing workflow against current `main` and wait for success.

## Android signing secrets

Never commit a `.jks`/`.keystore` file or passwords. Configure repository Actions secrets with these exact names:

```text
ANDROID_KEYSTORE_BASE64
ANDROID_KEY_ALIAS
ANDROID_KEYSTORE_PASSWORD
ANDROID_KEY_PASSWORD
```

On Windows PowerShell, encode an existing keystore as one-line Base64:

```powershell
$bytes = [IO.File]::ReadAllBytes("C:\path\to\your-upload-key.jks")
[Convert]::ToBase64String($bytes) | Set-Content -NoNewline .\keystore.base64.txt
```

Retain the correct signing/upload key for application update continuity. If Google Play App Signing is enabled, CI normally uses the registered upload key rather than Google's protected app-signing key.

## Historical publication failure

The earlier candidate `a020647bfd7dacb49727b4683bede6807eec7d67` used a historical 27-file contract. [Publish Release run 36470448493](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/36470448493) failed during `Prepare draft and upload exact asset set`: `cat: release/notes/v0.7.3.md: No such file or directory`. That failed run did not create a public v0.7.3 release. It does not describe the current 39-file asset contract or current candidate test results.

The notes file is now present, and preflight checks it before the publisher can delete a stale draft. A new source commit requires successful CI and **Build Release Artifacts** on the new exact SHA, followed by `mode=validate` and `mode=publish`. Do not select the old build run ID.

## Draft-release retry behavior

The publish transaction is retry-safe. GitHub does not expose a draft release through the normal `releases/tags/{tag}` REST lookup used for published releases. A failed publish can therefore leave an `untagged-*` draft even though the final tag does not exist yet. The workflow resolves drafts from the release collection, recovers a draft that targets the exact current `main` SHA, removes any partial asset set, re-uploads the validated assets, and carries the numeric release ID into the final publish step. If a draft with the same tag targets an older SHA, the authorized publish transaction deletes that stale draft and creates a fresh draft for the current exact SHA.

Release API collections, draft responses and final publication responses are read from JSON files. They must not be exported through environment variables: the existing release collection already exceeds Linux's per-variable size limit.

If `Prepare draft and upload exact asset set` fails, inspect its logs before retrying. A publisher-only correction may reuse a verified candidate within the explicit allowlist; application changes require a new successful artifact build.

## YoungLion package distribution

The existing build, platform QA, GitHub publication and QtIFW update gates remain authoritative. After a successful **Publish Release** in publish mode, two separate reusable workflows distribute stable releases. A GitHub `release: published` event also triggers the workflows for releases published outside the normal publisher. The publisher explicitly calls both reusable workflows because publication using `GITHUB_TOKEN` does not trigger another workflow through a release event. Drafts and prereleases are not distributed.

- **Distribute Published Release** mirrors the exact versioned GitHub asset allowlist, checks every GitHub SHA-256 and byte count, signs APT/RPM repositories and writes an immutable per-release distribution index to `leominigames/releases/<tag>/distribution.json` on the YoungLion R2 package bucket.
- **Distribute Linux Channels** supports Arch/pacman (x86_64), Alpine APK (x86_64 and aarch64), private Flatpak (both release architectures), Fedora COPR, Ubuntu Launchpad PPA, Snap (amd64), and openSUSE OBS. Arch and Flatpak import the already published, checksum-verified release assets. Source channels build from the tag; backend deployment files are excluded from source archives.

For an existing release, select **Actions → Distribute Published Release** or **Distribute Linux Channels**, choose `main`, enter a stable tag (for example `v0.7.5`), and leave `publish` unchecked for verification/build only. For Linux channels, select `all` or an individual channel. Once the evidence is satisfactory, repeat with `publish` checked. No tag or new GitHub release is created by distribution. Publication is restricted to the authorized release publisher for manually dispatched workflows. Failed channel submissions may be retried individually; store-side builds and acceptance may be asynchronous.

### Configuration

Use existing YoungLion organization secrets/variables with access granted to this repository. Never add their values to Git. The main distribution workflow expects `APT_GPG_PRIVATE_KEY`, `RPM_GPG_PRIVATE_KEY`, optional corresponding `*_GPG_PASSPHRASE`, `R2_ACCESS_KEY_ID`, `R2_SECRET_ACCESS_KEY`; variables `R2_ENDPOINT`, `R2_BUCKET_NAME`, `PACKAGE_REPOSITORY_URL=https://packages.younglion.xyz`, `RPM_GPG_FINGERPRINT`, and optionally `APT_GPG_FINGERPRINT`.

Extended channels use the corresponding credentials from Music Player: `PACMAN_GPG_PRIVATE_KEY`, `PACMAN_GPG_PASSPHRASE`, `PACMAN_GPG_FINGERPRINT`, `PACMAN_REPO_NAME`; `APK_SIGNING_PRIVATE_KEY`, `APK_SIGNING_PUBLIC_KEY`, `APK_SIGNING_KEY_NAME`; `COPR_CONFIG`, `COPR_OWNER`, `COPR_PROJECT`; `LAUNCHPAD_GPG_PRIVATE_KEY`, `LAUNCHPAD_GPG_PASSPHRASE`, `LAUNCHPAD_GPG_FINGERPRINT`, `LAUNCHPAD_PPA`, `LAUNCHPAD_SERIES`; `SNAPCRAFT_STORE_CREDENTIALS`, `LEOMINIGAMES_SNAP_NAME` (default `leominigames`); `OBS_SOURCE_CONFIG` or `OBS_TRIGGER_TOKEN`, `OBS_PROJECT`, `LEOMINIGAMES_OBS_PACKAGE` (default `leominigames`); `FLATPAK_GPG_PRIVATE_KEY`, `FLATPAK_GPG_PASSPHRASE`, `FLATPAK_GPG_FINGERPRINT`. Snap name registration, store permissions, licensing policy acceptance and any required OBS source provisioning must be handled before publication. An OBS runservice token alone cannot create a missing package.

Repositories are app-scoped snapshots; neither workflow overwrites shared organization-level stable APT/RPM/pacman indexes or Music Player objects. The public URL exists only after a successful distribution run. AUR and public Flathub submissions are not automated; the current host is source-available, not OSI open source, and store policies must be respected. Alpine output is a candidate for NuraOS where its package ABI/runtime are compatible; it is not a verified NuraOS device build.

The Linux native CI workflow checks the declared DEB/RPM/Arch architecture against the matrix before installation; the existing clean-runtime job continues to test installed games, codecs and audio. Android CI and artifact builds attempt SDK, NDK and emulator package installation up to three times, waiting 10 and 20 seconds between failures. The final sdkmanager failure stops the job. The Android TLS smoke probe uses the production catalog User-Agent and Accept headers; TLS certificate validation and the HTTP 200 requirement remain mandatory. On failure, Android logs selected response headers (Server, CF-Ray, CF-Mitigated, Content-Type) and the host runner performs a separate diagnostic request with the same headers. This does not turn a failed catalog test into a pass.


### Operator recovery after external service failures

- **HTTP 403 on Android:** inspect the failing job's `android-*-launch-evidence` artifact, especially `tls-logcat.txt` and `host-catalog-http.txt`. Compare UTC timestamps and CF-Ray with Cloudflare Security Events and origin/cPanel ModSecurity logs. An HTTP 403 after successful TLS negotiation is an HTTP rejection, not an OpenSSL dependency failure. Correct only the blocking rule for the intended public read-only catalog route; never disable certificate verification, authentication, or the WAF globally. The Android test still requires a successful HTTPS catalog response.
- **Snap SDK download:** the Snap build retries a recognized SDK installation/network failure once and retains `snapcraft-diagnostics`. It does not retry an arbitrary CMake/build failure. The Snap name must be registered to the YoungLion publisher, and `LEOMINIGAMES_SNAPCRAFT_STORE_CREDENTIALS` (preferred app-specific repository secret) or `SNAPCRAFT_STORE_CREDENTIALS` (shared fallback) must allow upload/release for that exact name. This avoids replacing Music Player's existing scoped credential. Dispatch `channel=snap`, initially with `publish=false`.
- **OBS:** an OBS runservice token cannot create a package or upload a release archive. For automatic publication configure `OBS_SOURCE_CONFIG` as an authenticated osc configuration with write access to the LeoMiniGames package in the YoungLion project. Alternatively download `obs-source` from the Actions run, extract it, log in with osc and run:
  ```sh
  bash packaging/obs/upload-source.sh home:younglion leominigames 0.7.5 /path/to/extracted/obs-source
  ```
  Use the actual tag version and archive path. The helper creates a missing package only with authorized source-write credentials, commits the release sources, and refuses to overwrite an existing `_service` or `_link`. Verify build repositories and remote publication in OBS. For later fully automated source uploads, configure the source-write secret rather than relying on a runservice trigger alone.
- **APT/RPM/R2:** a successful verify-only run does not sign or publish anything. Dispatch **Distribute Published Release** with `publish=true` after checking the signing and bucket credentials. Existing valid release assets are reused; do not create a replacement release or rerun previously successful external source-store submissions unnecessarily.
