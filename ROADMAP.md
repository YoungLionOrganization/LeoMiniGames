# LeoMiniGames · roadmap

## Proposed delivery order

Use the linked checks to identify gaps first. If the current implementation already passes, record the evidence and skip the change. These proposals carry no release commitment.

1. Resolve deployed Qt 6.12 regressions against legacy fixtures. [Checks 1.1 and 1.2](ARCHITECTURE.md#L15-L27)
2. Reconcile updated catalog entries with installed trust snapshots. [Checks 2.1 and 2.2](ARCHITECTURE.md#L29-L41)
3. Qualify save recovery and servicing on each target before a signed candidate. [Checks 3.1 and 3.2](ARCHITECTURE.md#L43-L55)

## Verification plan

Baseline `592cbd01cb`. Read the [architecture preamble](ARCHITECTURE.md#system-boundary) and [agent rules](AGENTS.md). These proposed checks track evidence separately from feature delivery. Existing release plans and policies retain their priority.

Start with 1.1. Use its baseline for downstream comparisons. Within each group establish the normal case before the edge case. Record revision, environment, path, input and observed result beside each completed leaf. Keep partial work open and add child IDs without renumbering. Recheck parents after every change.

- [ ] 1.0 Catalog compatibility — [contract](ARCHITECTURE.md#L15-L19)
  - [ ] 1.1 Load a supported API 0.7 fixture and record the selected entry. [Evidence criteria](ARCHITECTURE.md#L21-L23)
  - [ ] 1.2 Reject an incompatible fixture without displacing the installed version. [Evidence criteria](ARCHITECTURE.md#L25-L27)

- [ ] 2.0 Installed trust — [contract](ARCHITECTURE.md#L29-L33)
  - [ ] 2.1 Reopen a trusted installation and compare its saved provenance. [Evidence criteria](ARCHITECTURE.md#L35-L37)
  - [ ] 2.2 Change catalog metadata and verify it cannot silently elevate installed trust. [Evidence criteria](ARCHITECTURE.md#L39-L41)

- [ ] 3.0 Session recovery — [contract](ARCHITECTURE.md#L43-L47)
  - [ ] 3.1 Resume a saved built-in session after a cold start. [Evidence criteria](ARCHITECTURE.md#L49-L51)
  - [ ] 3.2 Open a damaged save fixture and verify unrelated games retain their progress. [Evidence criteria](ARCHITECTURE.md#L53-L55)
