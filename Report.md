# Desktop Airspace Firmware — Codebase Analysis Report

## Architecture Overview

**Desktop Airspace** is an ESP32-powered desktop ADS-B radar display running Arduino/FreeRTOS. It aggregates aircraft data from 5 providers (ADSB.lol, ADSB.fi, Airplanes.live, OpenSky Network, local dump1090/readsb) and renders a radar-style display on a connected screen, with a web-based configuration panel served from port 80.

### Three-Task FreeRTOS Architecture

| Task | Core | Stack | Responsibility |
|------|------|-------|----------------|
| `providerTask` | 0 | 7KB | Poll providers every 5s, ingest into radar engine |
| `mapTask` | 1 | 12KB | Download/refresh map tiles and airport points |
| `enrichmentTask` | 0 | 10KB | Background route/metadata enrichment via ADSBDB API |

All network access is serialized through `networkMutex_` — a critical design decision preventing ESP32 TLS heap exhaustion from concurrent HTTPS connections.

### Provider Fallback Chain (Auto Mode)

The `ProviderManager::fetch()` method implements a carefully orchestrated cascade:

1. **ADSB.lol** (primary, no TLS required)
2. **Local receiver** (if configured — dump1090/readsb compatible API)
3. **ADSB.fi** (heap-gated: needs 56KB free / 30KB max block)
4. **OpenSky Network** (60s cache, heap-gated, only if primary failed or cache expired)
5. **Airplanes.live** (30s cache, last resort, heap-gated)

Provider selection uses priority: LocalReceiver(0) > AdsbFi(1) > AdsbLol(2) > AirplanesLive(3) > OpenSky(4). Lower = higher priority for merging decisions.

### Aircraft Merging Strategy

`mergeAircraft()` fills missing fields from lower-priority providers into higher-priority ones using `fillIfMissing()`. Dynamic position/speed data is only updated when the incoming provider has higher priority OR the message age difference exceeds 2 seconds at equal priority. Static metadata (callsign, registration, type code, etc.) uses fill-if-missing semantics — the first provider to supply a value wins.

---

## Key Observations & Potential Issues

### 1. Config schema migration is extensive and error-prone

`Config.cpp` has migrations for schemas 1 through 12 (lines 134–232). Each migration hardcodes specific color/value changes. If a user skips from schema 1 directly to 13, the chained `if`-statements handle it correctly since each checks `loadedSchema < N`. However, this is 98 lines of migration logic embedded in the load path — any future field addition requires another migration block.

**Recommendation**: Consider a per-migration function registry or external migration scripts to keep the load path clean.

### 2. Web server has no actual authentication

`requireAuth()` (WebServerApp.cpp:37–41) always returns `true`. The session token system exists (`sessionToken`, cookie checking, `/api/login`) but is never enforced on any endpoint. All API routes are publicly writable — anyone on the network can change WiFi credentials, reboot the device, or perform factory resets.

**Severity**: High — critical security gap.

### 3. OTA upload has no integrity verification

The OTA handler (WebServerApp.cpp:914–947) writes incoming bytes directly to flash with `Update.write()` but never calls `Update.verifyChecksum()`. A corrupted upload would silently brick the device until serial recovery. The `Update.hasError()` check at line 917 only verifies the Update library's internal state, not actual binary integrity.

**Severity**: High — bricking risk with no recovery path.

### 4. Config import body has a 12KB hard limit

WebServerApp.cpp:1224 caps incoming config import at 12000 bytes (`if (total > 12000) return;`). This truncates large JSON payloads silently — the partial document would fail JSON parsing and return "invalid preferences JSON". Not a bug per se, but the failure mode is opaque.

### 5. `outerRangeRingEnabled` is hardcoded to `false` everywhere

It's set to `false` in:
- Config.cpp:61 (load)
- WebServerApp.cpp:230 (status endpoint)
- WebServerApp.cpp:991 (config GET endpoint)
- Config.cpp:359 (save endpoint)

The field exists in `AppConfig` but is never read from or written to the config file. It's dead code — either a feature that was abandoned or one that's not yet wired up.

### 6. Label density is hardcoded to 10

`config_.labelDensity = 10` appears in:
- Config.cpp:68 (load)
- WebServerApp.cpp:293 (applyStyleDefaults)
- WebServerApp.cpp:769 (status endpoint)
- WebServerApp.cpp:1000 (config GET endpoint)
- WebServerApp.cpp:1201 (config POST endpoint)

The field exists in `AppConfig` but is never loaded from or saved to disk. Another dead field.

### 7. Range rounding can produce unexpected values

The range rounding logic `((requestedRange + 2) / 5) * 5` rounds to the nearest 5, but with integer division quirks:
- Request 13nm → `((15)/5)*5 = 15`
- Request 17nm → `(19/5)*5 = 15` (integer division truncates)
- Request 18nm → `(20/5)*5 = 20`

The formula rounds to nearest 5 with ties going up at the midpoint. It's reasonable but documented nowhere.

### 8. Enrichment task uses raw heap allocation without RTOS protection

Application.cpp's enrichment task creates `WiFiClientSecure` and `HTTPClient` objects via `new` and deletes them explicitly. While the `networkMutex_` protects concurrent access, individual allocations aren't mutex-protected. On ESP32, `malloc` is thread-safe in FreeRTOS, but if an exception occurs between `new` and the corresponding `delete`, memory leaks can occur.

### 9. Squawk emergency detection uses magic number comparison

AdsbExchangeJsonProvider.cpp normalizes squawk codes: 7700=Emergency, 7600=Radio fail, 7500=Security. These are correct ICAO standards, but they're written as bare integers without named constants. A reader has to know or look up what these numbers mean.

**Recommendation**: Define `constexpr uint16_t kSquawkEmergency = 7700;` etc.

### 10. Web panel is well-designed

The embedded HTML panel (WebServerApp.cpp:236–712) is a complete single-page app with:
- Tabbed navigation (Preferences, Setup, Diagnostics)
- Debounced auto-save (300ms for range inputs, 700ms for others)
- Wi-Fi scanning with network list dropdown
- Config import/export via JSON file
- OTA firmware upload
- Diagnostics download

It uses `setInterval(refresh, 5000)` for status polling and the "Apply Location" explicit-apply pattern prevents accidental coordinate drift.

### 11. Config save is atomic via write-then-rename

`saveAtomic()` writes to `/config.tmp`, then `LittleFS.remove(kConfigPath)`, then `LittleFS.rename(kTempPath, kConfigPath)`. This is a standard atomic-write pattern that protects against power loss during config saves — if power fails mid-write, the old config remains intact on the next boot.

### 12. GPS/timezone dependency implied but not enforced

The default timezone is `Asia/Jerusalem` and the home location defaults to Tel Aviv (32.0853, 34.7818). The theme supports `AutoSun` mode which presumably uses these for sunrise/sunset detection. There's no NTP or GPS dependency visible in the code — if the ESP32's internal RTC drifts, AutoSun timing would be wrong.

---

## File Structure Summary

```
firmware/
├── main.cpp                          # Entry point, boot diagnostics
├── src/
│   ├── app/Application.cpp           # Core orchestration: WiFi, tasks, enrichment
│   ├── config/Config.cpp             # JSON persistence, schema migrations
│   ├── web/WebServerApp.cpp          # AsyncWebServer, embedded panel, OTA
│   └── providers/
│       ├── ProviderManager.cpp       # Multi-provider fallback chain
│       ├── AdsbExchangeJsonProvider.cpp  # Generic ADSB exchange handler
│       ├── OpenSkyProvider.cpp       # OpenSky Network API
│       ├── LocalDump1090Provider.cpp     # Local dump1090/readsb
│       └── ...
└── include/
    ├── aircraft/Aircraft.h           # Aircraft data model with OptionalField<T>
    ├── geo/Geo.h                     # Geographic projection utilities
    ├── providers/IDataProvider.h     # Provider interface + error/status types
    ├── config/Config.h               # AppConfig struct, ConfigManager
    ├── app/Application.h             # Three-task orchestration class
    ├── web/WebServerApp.h            # Web server facade
    └── ...
```

---

## Priority Recommendations

| Priority | Issue | Impact | Effort |
|----------|-------|--------|--------|
| **P0** | Implement actual authentication on write endpoints | Anyone can reconfigure device or factory reset | Medium |
| **P0** | Add OTA checksum verification | Corrupted firmware bricks device with no recovery | Low |
| **P1** | Remove dead fields (`outerRangeRingEnabled`, `labelDensity`) or wire them up | Code clarity, reduces confusion | Low |
| **P2** | Replace squawk magic numbers with named constants | Readability | Trivial |
| **P2** | Document range rounding formula | Maintainability | Trivial |
| **P3** | Add NTP sync for AutoSun theme accuracy | Feature correctness | Medium |
| **P3** | Clean up config migration code | Long-term maintainability | High |
