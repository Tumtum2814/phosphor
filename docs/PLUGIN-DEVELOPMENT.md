# Compiled-in plugin API (v1 foundation)

This branch adds infrastructure only. Spotify, stocks and pet screens in `design/plugins/` are browser design studies, not registered production firmware plugins.

## Registration

Include `Apps.h`, define a firmware-lifetime immutable `App` descriptor using the existing callbacks, then register it from the startup/UI task:

```cpp
bool ok = Apps_RegisterPlugin(&MY_APP, Mode::Play,
                              APPS_PLUGIN_API_VERSION, true);
```

Check the result. A failed registration must not be advertised as installed. Existing callbacks handle enter/exit, draw, gestures, tick, touch and redraw cadence. Use the current theme drawing helpers. Do not block the display loop with network requests.

Keys match `[a-z][a-z0-9_-]{0,31}`. IDs must be unique, including built-ins. API version must match. Descriptors and their strings must outlive the registry. Registration is startup/UI-task only; there is no thread synchronization or dynamic unload.

The initial implementation deliberately preserves six visible tiles per menu, rejecting registrations that would overflow it. With current built-ins that permits one additional Tools plugin and three additional Play plugins. Disabled plugins reserve their IDs/capacity. A later expansion should add tested pagination rather than silently hide overflow.

## Runtime and persistence

`Apps_SetPluginEnabled(key, enabled)` changes runtime state only. Persistent preferences flow through the existing settings mechanism. Disabling an active plugin exits it and performs its cleanup.

`GET /api/settings` returns stored preferences:

```text
plugin=example|0
```

It also returns read-only metadata for registered plugins:

```text
plugin_available=example|Example|Example|0
```

The final value is effective enablement. Browser settings renders only registered plugins, and preserves preferences for currently uninstalled ones without advertising their screens. Saved preferences override registration defaults. At most 32 unique preferences are stored.

To persist changes, use existing `POST /api/settings` with `X-Phosphor: 1` and the complete settings body as produced by the web UI. Do not POST a partial body assuming all unrelated settings will be retained: follow the existing settings contract. Never send `plugin_available` metadata as an editable setting. The custom header is a cross-site write guard, not authentication; keep the device on a trusted LAN.

## Verification

From the repository root:

```sh
TMPDIR=/Users/tom/.hermes/cache/scratch SANITIZE=1 sh tools/test_plugins.sh
node design/plugins/verify.mjs
./build.sh
```

The host suite exercises the real Apps/settings sources using hardware/filesystem test doubles, registry rejection, lifecycle cleanup, preference reload/failure rollback and browser JavaScript serialization. These tests do not prove device-side filesystem or hardware behavior.

Parent verification completed with ESP32 core 3.3.12: firmware 2,205,170 bytes, static globals 120,864 bytes, asset pack 932,532 bytes. Runner regression checks also passed. No board was flashed and no live settings were written. These are development binaries; `build.sh` derives a version from Git tags and does not make uncommitted changes an upstream release.
