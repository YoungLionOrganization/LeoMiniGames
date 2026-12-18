# Lifecycle

The host attaches the external root Item and invokes optional zero-argument root methods. It also emits matching Lifecycle signals. Choose one place for a side effect: implementing `function save()` and also saving in `onSaveRequested` causes duplicate work.

| Root callback | Signal | Host use |
| --- | --- | --- |
| load | loaded | After QML creation / Component.onCompleted; restore state here. |
| start | started | Start once after load. |
| pause | paused | Inactive/manual pause; gate input/timers. |
| background | backgrounded | Host goes inactive/hidden/suspended. |
| save | saveRequested | Serialize synchronously; host subsequently force-saves. |
| foreground | foregrounded | Active again, before resume. |
| resume | resumed | Resume active gameplay. |
| close | closed | Once during coordinated close. |
| unload | unloaded | Release game resources; host clears root/engine. |

Typical startup is create → Component.onCompleted → load → start. After successful load and start, background is pause → background → save → forceSave; foreground is foreground → resume. Close is save → forceSave → close → unload → host engine/resource retirement. The host skips automatic save hooks and commits if creation or initialization did not complete, or if the lifecycle no longer owns the active save session. Failed launches preserve existing primary and backup files and do not create a new autosave. Explicit SDK save calls retain their existing semantics. Multiple OS state notifications can emit background/save more than once, so make hooks idempotent. Pause/resume/start/close are guarded by the host.

```qml
property bool sessionPaused: false
function pause() { sessionPaused = true }
function resume() { sessionPaused = false }
Timer { interval: 1000; repeat: true; running: !sessionPaused; onTriggered: tick() }
```

Host GameClock and GameAudio follow pause/resume. Your QML Timer/animations/requests still need game-specific gating. Read clocks for elapsed active time instead of wall-clock differences. GameInput resets on focus/background; do not replay stale held actions.

Lifecycle.pause/resume can request a manual pause/resume. Do not call them recursively from their own callbacks. Use **App.closeGame()** to navigate out and run the host teardown; calling Lifecycle.close/unload alone is not navigation. External games do not receive attach(). Missing hooks are legal in legacy content.

### External session service lifetime

Each external QML engine receives its own `App` facade. Once the host retires the session or unloads the engine, its game properties return empty values and `App.closeGame()` has no effect. This also applies when the next session uses the same game ID. A failed save that blocks closing keeps the current facade active.

The engine also receives its own `Settings` and `GameSettings` objects. They use the active game’s storage and preserve its settings schema. On unload, both lose access to storage before deferred engine deletion. Queued writes, including changes to global sound preferences, and queued clears then have no effect.

External `Audio` and `GameAudio` commands reach the host mixer only while their engine is active. Unloading disconnects the session from audio errors and prevents late commands from changing playback or group volume. The host continues to manage pause and resume.

The host processes keyboard events once and forwards action signals to the active external `GameInput` object. On unload, that object stops receiving events. Its state queries return neutral values and queued presses, resets and focus changes cannot affect the next game.

The active `GameSave` object uses the host’s checkpoint data and runs migration callbacks in the game engine. After unload it exposes no game ID or slots. Reads return the supplied fallback, writes have no effect and save operations return false. A rejected close keeps the active save service available.

On unload, `GameEvents` stops sending and receiving events. `GameStats` and `Achievements` stop forwarding changes, hide the next game’s identity and ignore late writes and retries. Progress already committed by the active game remains available when it reopens.

After unload, `GameLogger` stops reporting new errors and ignores queued log calls. Late `Haptics` commands no longer request vibration. An effect already sent to the device can finish.

`GameResources` resolves paths for the game that opened the engine. After unload, URL lookups return empty URLs and file checks return false. `Lang` and `GameI18n` stop accepting language changes. Retired translation calls return the supplied fallback or key without reading the next game's bundle.

`Lifecycle` and `Viewport` forward host events only for the active external engine. A retired engine cannot unload the next game or resize its viewport. `GameTheme` and `ThemeRuntime` refer to one object per engine and cannot select themes after unload. `GameRuntime` exposes stateless version and compatibility queries.
