# Trusted Native / Level 3 Plugins

Level 3 is a runtime trust decision, not a manifest permission. A normal RCC package cannot become native or trusted by setting `plugin_level: 3`, `native: true`, `verified: true`, or similar fields.

The current desktop loader accepts a native Qt plugin only when it is explicitly listed in the application-data `plugins/trusted-native.json` snapshot and all of these checks succeed:

- `reviewed` is `true`;
- `publisher_verified` is `true`;
- `sha256` is a 64-character SHA-256 digest and exactly matches the library bytes;
- `file` is a plain filename inside the trusted plugin directory (no path traversal);
- `api_version` is compatible with the current native plugin API (currently `1`);
- `qt_major` matches the running Qt major version;
- Qt recognizes the file as a loadable library and the normal `IGamePlugin` metadata/API validation succeeds.

Example trust snapshot:

```json
{
  "plugins": [
    {
      "file": "ExampleTrustedPlugin.dll",
      "sha256": "<64 lowercase hex characters>",
      "reviewed": true,
      "publisher_verified": true,
      "api_version": 1,
      "qt_major": 6,
      "signature": null
    }
  ]
}
```

`signature` is reserved for a later signed publishing flow. v0.7.3 does not pretend that a signature has been verified when no signature infrastructure exists. Android does not dynamically load Level 3 libraries in this release.

For compile-only native example/API and matching-kit requirements see [Native SDK](sdk/NATIVE_API.md). The native IID/ABI stays 1.0; the QML host API is separately 0.7.

## Desktop startup recovery

Launch LeoMiniGames with `--safe-mode` to skip all external native plugins for one session. Built-in games remain available. This switch takes precedence over `--retry-native-plugins`.

Before loading a verified external library, the launcher atomically writes its filename and digest to `native-startup.json` in the application data directory. If writing fails, the launcher skips further external loads. After the main QML window loads and the event loop starts, the launcher clears the marker. Later plugin reloads keep the marker until loading returns.

If startup is interrupted, subsequent launches skip external native plugins. The last recorded library is a diagnostic lead. An unrelated interruption can also leave the marker behind. Review the library and its entry in `plugins/trusted-native.json`. Remove the affected entry from the reviewed snapshot to disable that plugin, then launch with `--retry-native-plugins` to try the remaining reviewed libraries. The usual trust checks still apply. Recovery preserves saves, libraries and the trust snapshot.

An in-process hang requires an external watchdog or manual termination and restart. This mechanism cannot isolate a plugin or recover from a crash after startup has completed.
