# LMG-01 · Restore Android launch and finish pending stabilization

**Status** — Active

Inspect open pull requests and CI before starting a replacement fix. Track the exact failing ABI, artifact and emulator. Keep marketplace, installed package and running session identities distinct.

## Required outcomes

1. **Restore Android launch.** Compare [run 49625470373](https://github.com/YoungLionOrganization/LeoMiniGames/actions/runs/49625470373) with current CI. Diagnose x86, x86_64 and universal emulator launch failures separately from dependency downloads and catalog HTTP errors (#17, #18). Demonstrate startup to an interactive screen for all three, with ARM builds still passing. Keep launch assertions enabled.
2. **Finish the pending review set.** Recheck #135, #136, #156 and #170–#176. For each record the integrated fix and test, an equivalent replacement or evidence that the change is obsolete. Resolve overlap before integration. Do not duplicate patches or merge without authority.
3. **Protect sessions and saves.** Exercise interrupted native startup and recovery, expired developer sessions, nested checkpoints, quota refusal followed by retry, invalid saved times and rapid game switches. Verify last good progress survives restart and stale achievements or stats never reach another game.
4. **Verify the player-facing result.** Test offline use of an installed mod, conflict actions opening only the intended game and recovery from a broken theme. Verify one active theme, safe fallback, landscape safe areas (#32), and a hideable side panel with centered chess board (#13). Check audio after switching games and smoke-test an installed Linux package.

## Completion

Require the fixes on main, passing affected CI and a reproducible QA record for the listed flows. Report any separate store or publishing restrictions. Do not expand into new games or blanket backlog closure.

Follow [RULES.md](RULES.md) for evidence, interruption and reset. Only the listed outcomes are in scope. [ROADMAP.md](ROADMAP.md) supplies the detailed contracts.
