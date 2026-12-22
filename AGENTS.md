# LeoMiniGames · agent instructions

## Current assignment and handoff

Read [RULES.md](RULES.md) and [GOAL.md](GOAL.md) before selecting work. For a file-driven `/goal`, use the named outcomes to limit roadmap selection. Follow explicit owner requests independently. An idle goal authorizes no backlog work.

Match each proposed patch to an existing PR or regression before starting. Verify the integrated result as well as the isolated fix.

On every resume compare remote main, your working revision and existing evidence. Record the next unmet check before yielding. Preserve the goal on failure or interruption. Verify the reset on main before marking the Codex goal complete. Stop there, even if more roadmap items remain.


## Repository contract

Preserve source-available licensing, CLA and official distribution restrictions. Keep catalog compatibility distinct from trust and installed provenance. Verify each signed candidate independently. Separate real device results from package checks. Treat HarmonyOS and pixel format proposals according to their own plans.

Read the applicable local sources before editing — [LICENSING.md](LICENSING.md), [docs/DEVELOPER_GUIDE.md](docs/DEVELOPER_GUIDE.md), [docs/roadmap/NEXT_PATCHES.md](docs/roadmap/NEXT_PATCHES.md), [docs/roadmap/HARMONYOS.md](docs/roadmap/HARMONYOS.md), [docs/roadmap/PIXEL_FORMATS.md](docs/roadmap/PIXEL_FORMATS.md), [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md), [LICENSE](LICENSE), [README.md](README.md).

Read the [architecture](ARCHITECTURE.md) preamble once. Pick the smallest relevant open ID in the [roadmap](ROADMAP.md), then read its linked section, ancestors and prerequisites. Keep IDs stable. Add children for partial work. Check a leaf only with its source, test or fixture, revision and observed result; documented baseline facts may be checked only when explicitly labeled as such. Reopen contradicted claims. Check a parent only after every child passes.

## Roadmap-driven development and context budget

1. Confirm the current branch/SHA, applicable instructions, issue/PR state and exact task scope. Read ROADMAP.md's rules and the shared preamble; retrieve only the relevant architecture line ranges from the same revision. Parent ranges cover only their own contract. Do not load large historical reports, unrelated files or entire architecture for a narrow task.
2. Select the smallest uncompleted requirement(s) and their dependencies; prefer P0 data-loss, security, startup and release blockers. Reproduce issue reports on current source. If scope is missing, add a stable leaf or child with acceptance criteria rather than renumbering existing IDs.
3. Inspect the actual ownership paths and nearest tests. State assumptions, platform limitations, trust boundaries and migration risks. Establish a failing regression where possible; implement the smallest compatible change and re-run relevant checks. Use separate focused commits for unrelated work.
4. Record evidence: exact revision, source path, fixture/test, environment, command and observed outcome. A checked documentation/configuration fact is not runtime evidence. Do not treat a merged PR, configured workflow, green build or artifact inspection as physical-device or live-service verification. Keep incomplete or unverified work unchecked.
5. Update architecture, roadmap, issue references and specialized docs together when contracts change. Run `python3 tools/sync_roadmap_refs.py` and `python3 tools/sync_roadmap_refs.py --check`; never hardcode guessed line ranges. Recalculate parent status, preserve IDs, and do not close issues solely because they were documented.
6. Review the final diff and report completed brief IDs, commits, tests, external blockers, unverified targets and remaining work. Avoid counting commits or checked items as progress without evidence.

## LeoMiniGames non-negotiable engineering constraints

- Keep the Qt/C++ core lightweight, portable and modular. Use platform capability checks and adapters; do not regress existing targets to support one OS. Prefer native Qt/standard library and existing services before adding a dependency. Keep game rules outside visual theme data.
- Preserve raw RCC (`rcc-v1`), legacy v0.5/v0.6 adapters and API 0.7 compatibility; keep native ABI 1.0 distinct. L1/L2/L3 are authority/capability boundaries, not quality labels. Separate manifest compatibility, installed identity, publisher review, signatures and runtime permission. Separate QQmlEngine is not proof of a security sandbox. Never allow a manifest or catalog badge alone to grant native trust.
- Stage and validate package/theme/save mutations before commit, preserve previous good state on error, enforce quotas and path confinement, and make crash/restart recovery deterministic. Scope SDK, input, callbacks, networking, audio and diagnostics to the active session generation. Preserve exactly one active data-only theme and a built-in recovery theme.
- Measure startup, frame time, memory, disk, package size and network costs before optimizing. Evaluate eager loading, lazy loading, unloading and bounded caching by device capacity; release retired sessions and avoid speculative global caches. Preserve offline game operation and user data.
- Keep the core ad-free; no forced telemetry, pay-to-win or loot boxes. Crash/feedback reporting must be explicit, redacted and opt-in. Payment, creator revenue-share, new formats and subscriptions require approved design and applicable legal policy. YLSpec, YLPlugin, YLPkg, .ylpix and .ylpxm remain separate proposed contracts until approved and tested.
- Maintain game/host translations, Light/Dark/System where applicable, semantic aliases, keyboard/touch accessibility, safe areas and responsive layouts. Test all supported themes, locale fallback and lifecycle transitions relevant to the change.
- Preserve source-available licensing and existing SPDX identifiers. Do not change license, publisher authority, credentials, release tags, package identity, store listing, CDN objects or production deployment without explicit scope/authorization. Never delete old package copies before verified migration and rollback approval.
- Validate the exact candidate against the configured platform/ABI matrix, source tests, package metadata, clean install/update/repair and security gates. Record build, emulator, physical device and production service evidence separately. Preserve the protected manual publication policy; do not claim a signed/verified release or store readiness without actual evidence.

## Owner workflow · Atomic & Incremental Commits

These defaults apply to every personal and organization project unless the owner explicitly changes them. Keep repository-specific constraints in force. Inspect the tree, working changes, history, relevant policies and nearest instructions before editing. Preserve unrelated work. Break the task into observable increments with a check for each.

- Review the diff, run relevant checks and commit each meaningful increment promptly during development. Never save the entire task for a final batch. Prefer a single file when independent. Keep coupled changes together so each commit remains coherent, reviewable, traceable, reversible, testable and buildable. Never split just to increase the count.
- Separate features (`feat`), fixes (`fix`), architecture and restructuring (`refactor`), formatting and visual changes (`style`), optimization (`perf`), tests (`test`), documentation (`docs`), build and packaging (`build`), automation (`ci`), maintenance (`chore`) and reversions (`revert`) when independent. Isolate dependencies, cleanup, security, platform compatibility and newly discovered defects by purpose. Update tests and documentation alongside behavior.
- Use short, specific English Conventional Commits. Add a scope, explanation of why or breaking change notice where useful. Check staged files for unrelated edits, secrets, temporary files and unnecessary build output.
- Use a suitable branch for substantial changes. Respect permissions and branch protections. Before a PR review changes, build status and relevant test results. Preserve the incremental history in review. Avoid unnecessary squash. Rewrite history only on explicit request or when repository policy requires it.

## Working with the engineering plugins

Apply each practice within its scope. Follow the project's own release, compatibility and review rules even when a tool is unavailable.

- **GitHub** · Confirm owner, repository, branch and revision. Read applicable issues, reviews and checks. Link changes to requirement IDs and evidence. Separate local results from remote CI. Never infer permission to publish, merge or change protection from write access.
- **Superpowers** · Select relevant skills first. Clarify material design choices and acceptance criteria before substantial implementation. Plan small verifiable steps. Reproduce bugs and trace the cause before fixing. For behavior changes, run a failing test, make it pass, then refactor. Check review feedback against the source. Run fresh verification and read its output before claiming completion.
- **Ponytail** · Question speculative scope. Reuse local code, then standard library and native capabilities before adding dependencies or custom machinery. Choose the smallest maintainable change that meets the contract. Preserve error handling, security, accessibility and tests. Measure before optimizing.
- **No AI Slop** · Keep the author's voice, vocabulary, uncertainty and meaning. Make minimal edits. Replace generic claims, filler and canned contrasts with concrete behavior, paths and results. Never invent citations, numbers or endorsements. For detection alone, quote the pattern and suggest a fix without rewriting or guessing authorship.
- **Elephant-Goldfish Model** · As builder, capture goals, assumptions, decisions and evidence. As reviewer, check the artifact against requirements with fresh context, looking for counterexamples, omissions and drift. Resolve findings with evidence and repeat affected checks. Distinguish self-review from independent review. When a phased protocol is invoked, respect its explicit checkpoints and approval boundaries.

## Security and evidence

Use the YoungLion security review approach within authorized scope. Trace data across trust boundaries, check permissions, dependency provenance, logs and CI exposure. Use synthetic fixtures, redact sensitive data and report private findings privately. Separate verified impact from hypotheses. Record the affected path, conditions, minimal fix, regression check and remaining risk. Keep credentials and personal data out of examples.

## Interface work · YoungLion UI and frontend

- Preserve the product's own identity, supplied references, native stack and extension points. Never impose a shared palette or framework. Use clear hierarchy, readable type, restrained motion and real actions. On brand sites keep the hero concise and brand-led, products below it and the footer curated and responsive.
- For new UI foundations offer reachable Light, Dark and System modes, persist the selection and follow OS changes in System. Use semantic tokens. Localize from the first language with stable keys, interpolation, fallback, locale formatting and glyph checks. Show a language selector only when there is a choice. Preserve existing catalogs and platform conventions.
- Separate editable prose (Markdown), diagrams (MMD), structured content and translations (JSON where appropriate) from behavior. Preserve live API or CMS ownership. Validate content and render it safely. Keep authorization outside the client.
- Verify the primary journey, loading, empty, error, disabled and success states, late responses, navigation, focus and retained input. Exercise narrow and wide layouts, large text, contrast, keyboard, touch and reduced motion as applicable. Fix overflow at its source. Defer expensive decoration. Keep narrow repairs scoped and report unverified devices or remaining gaps. Deliver working behavior and usage notes.
