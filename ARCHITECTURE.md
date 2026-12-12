# LeoMiniGames · architecture

Inspected [592cbd01cb](https://github.com/YoungLionOrganization/LeoMiniGames/commit/592cbd01cb00a1093cf212eba702ecfc8dd42dc9) on main. Read [agent rules](AGENTS.md) before editing. Use the IDs in the [roadmap](ROADMAP.md#verification-plan) to select the relevant section.

## System boundary

The Qt host coordinates built-in games, installed packages and QML. Catalog compatibility, trust decisions and local persistence have separate owners. A host update must preserve legacy content.

**Local references** — [LICENSING.md](LICENSING.md), [docs/DEVELOPER_GUIDE.md](docs/DEVELOPER_GUIDE.md), [docs/roadmap/NEXT_PATCHES.md](docs/roadmap/NEXT_PATCHES.md), [docs/roadmap/HARMONYOS.md](docs/roadmap/HARMONYOS.md), [docs/roadmap/PIXEL_FORMATS.md](docs/roadmap/PIXEL_FORMATS.md).

**Verification entry point** — Use CTest with the legacy fixtures and the Qt 6.12 lane. Repeat deployed-package checks for each candidate.

Each section identifies the implementation or distribution surface and the behavior to preserve. The two checks are acceptance criteria. They do not certify the baseline.

## 1. Catalog compatibility

[src/CatalogCompat.cpp](src/CatalogCompat.cpp) · [tests/test_catalog_compat.cpp](tests/test_catalog_compat.cpp)

Compatibility checks decide whether a package matches host capabilities.

### 1.1 Baseline

Load a supported API 0.7 fixture and record the selected entry.

### 1.2 Boundary case

Reject an incompatible fixture without displacing the installed version.

## 2. Installed trust

[src/InstalledTrustSnapshot.cpp](src/InstalledTrustSnapshot.cpp) · [tests/test_catalog_trust.cpp](tests/test_catalog_trust.cpp)

Installed provenance must survive refresh independently of mutable catalog labels.

### 2.1 Baseline

Reopen a trusted installation and compare its saved provenance.

### 2.2 Boundary case

Change catalog metadata and verify it cannot silently elevate installed trust.

## 3. Session recovery

[src/core/AppController.cpp](src/core/AppController.cpp) · [tests/test_builtin_persistence.cpp](tests/test_builtin_persistence.cpp)

The host coordinates game lifecycle and persisted progress across application restarts.

### 3.1 Baseline

Resume a saved built-in session after a cold start.

### 3.2 Boundary case

Open a damaged save fixture and verify unrelated games retain their progress.
