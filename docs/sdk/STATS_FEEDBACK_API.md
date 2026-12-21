# Local stats, achievements, haptics and logging

GameStats: highScore([name]), submitHighScore(score[,name]), counter(name), setCounter(name,value), increment(name[,amount]), gamesPlayed(), totalTimeMs(); changed notifies views. submitHighScore returns true only after a higher local score commits to disk. A default high score starts at 0, so lower-is-better results need your own metric/save rule. The host tracks session count/time; totalTimeMs excludes paused and background intervals. Bound metric names/data; local stats are not a leaderboard/cloud sync.

Achievements: unlock(id), isUnlocked(id), progress(id), setProgress(id,value), changed/unlocked(id). Progress is clamped to 0…1; unlock is local, idempotent and marks full progress. Manifest metadata does not define a server achievement program. Stats/achievements persist separately from GameSave, so they are not an atomic transaction with a board snapshot.

Both services expose the last committed state. A failed write emits `persistenceFailed()` and keeps pending changes in memory for the current game. `submitHighScore` and `unlock` return false on failure. A successful retry emits `changed()` and announces each newly committed unlock once. If a listener switches games, remaining unlock notifications from the previous activation stop. Returning to the same game reloads committed progress without replaying those notifications. Activation also emits `changed()` to refresh views.

Call `retryPending()` after resolving the storage problem. It returns true when nothing remains to write. A later mutation also retries pending changes. Each call to `increment` adds a new delta, so use `retryPending()` to retry an increment. Retry before switching games or quitting because pending changes do not survive either operation. Local commits are independent of cloud services.

Signed counter arithmetic saturates at 64-bit limits. A rejected metric insertion returns the stored counter value. New metrics reserve space for session accounting; full legacy stores preserve existing metrics instead of exceeding the reload limit. Repeated host session starts/ends are idempotent. Achievement progress ignores NaN/infinity; invalid stored numeric progress reads as zero.

Haptics.available, light(), medium(), heavy(), pulse("light"|"medium"|"heavy"). Android has the vibration implementation; unsupported platforms are no-op. Check available when useful, and keep haptics optional rather than blocking gameplay.

GameLogger.log(level,message[,source[,line]]) and lastError. Suggested levels are debug/info/warning/error. QML engine warnings are also captured by the host. The external facade cannot export arbitrary files; use Developer Lab's host diagnostics. Do not log credentials or assume a missing physical output device is a save failure.

Host diagnostics coalesce consecutive matches by session, level, message, source and line after redaction. Each batch accepts up to 64 records and 256 KiB of UTF-8 log lines. Repeats and overflow increment the host's lifetime `suppressedCount` without emitting another diagnostic or updating `lastError`. Clearing the visible history leaves the counter and pending writes intact.

A 100 ms timer hands the batch to one background writer and signals counter changes once per affected batch. While a write is running, the host keeps at most one pending batch. The local log includes a suppression summary. Normal shutdown waits for the writer and drains the pending batch. File output is best effort and a crash can lose buffered messages.
