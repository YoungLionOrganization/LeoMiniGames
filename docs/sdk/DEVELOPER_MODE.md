# Developer Mode / Developer Lab

Developer Lab is intentionally separate from normal installation. A local RCC is accepted only after a developer session is verified, copied into a session cache, hashed, structurally inspected, checked for id collisions/API compatibility, and mounted with native/L3 disabled.

Each import uses its own cache file. You can reimport the same RCC immediately. If verification fails or the current game cannot close, the previous import remains available. After a successful switch the old resource is unmounted and its own cache file is queued for deletion. The original file stays untouched.

The current backend contract available to this source tree supports scoped `lmg_...` developer API-key verification. The raw key is sent for verification and is not stored in QSettings/plaintext files. Explicit Remember key uses the system QtKeychain store; storage failures are reported and have no plaintext fallback. Redirects are rejected, and authentication responses are size-bounded. A browser OAuth native-app callback is not fabricated when the server does not provide that contract.

Local Developer RCC network access is disabled. Diagnostics can expose QML/runtime problems but external `GameLogger` cannot export arbitrary files. Device profiles simulate common viewport/safe-area sizes; they do not replace physical-device testing.


## API-key verification contract (v0.7.1)

Developer Lab verifies a scoped `lmg_...` credential with `GET /api/v1/developer/auth/verify`. It does **not** use the content-listing endpoint as an authentication probe. Verification checks that the key is active and belongs to an enabled developer account with an active publisher membership; legal/publishing onboarding and individual content scopes remain separate concerns. The endpoint returns key/developer/publisher metadata but never echoes the raw credential.

The client rejects redirects, bounds the response size, applies a network timeout, and retains the key only for the verification/optional system-keychain operation. Remembered credentials are verified again, logout invalidates stale operations and deletes the stored key.

### Local session lifetime

Successful verification unlocks local import and launch for at most 15 minutes. If the response includes a non-null `data.key.expires_at`, the earlier deadline wins. Use an ISO 8601 timestamp with a UTC designator or explicit offset. Invalid or elapsed timestamps leave Developer Lab locked. Older responses without an expiry use the local limit.

Import and launch check elapsed time and the absolute deadline even when timer delivery is delayed. Expiry locks new actions and preserves existing local work. Verify again to resume. A remembered key still requires online verification. An offline or rejected verification cannot extend a previous session. A remote revocation can remain unknown until the next verification, for up to the local session limit. Rotation replaces the old timer. Logout cancels pending verification and requests deletion of the remembered key.

This time limit governs local Developer Lab access. Publishing remains subject to server authorization on each request.
