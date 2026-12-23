# Changelog

## 0.1.0-dev

- Rebuilt the local phone panel around seven functional sections, with French beginner guides for Airframes and Geoapify keys, prerequisite-aware flight/map forms, visible slider values and section-scoped saves. A first-run assistant guides Wi-Fi, an explicitly confirmed location, optional map/tracking services and a final summary; completion persists on the radar while existing installations keep their preferences. Blank Wi-Fi passwords now preserve the saved secret unless an open network is explicitly selected.

- Added a masked Airframes API key field to the local phone panel, with explicit save/removal and export redaction. Flight requests now use certificate-verified HTTPS and the X-API-Key header; tracking pauses until a key is configured. Position and arrival requests share a persisted three-minute cooldown (at most 480 requests per 24 hours for one module), including error backoff and migration of the old two-minute deadline.

- When follow mode has no active position, it shows a slowly rotating Atlas Earth and a fixed configuration QR. An optional private phone-control link is stored only on the module; otherwise the QR opens its local panel. Existing position estimates and automatic return to radar on confirmed arrival are preserved.

- Confirmed Airframes arrival/landing events or actual arrival times now finish the exact tracked journey, disable its follow setting, stop its requests, and return an open flight screen to radar. Completion survives reboot; the next flight/date arms a new journey. Arrival checks share the existing request budget.

- Added the offline Atlas naturel globe with shaded terrain, ice, lakes and ocean relief from public-domain Natural Earth II data. The validated texture is installed atomically and cached in PSRAM; first-frame zoom previews and the original fallback globe remain available.

- Globe zoom now publishes a correctly projected preview on the first frame, then refines detail in the existing background buffer. Rapid +/- taps replace pending zoom work without waiting for the previous full surface render.

- Flight tracking no longer expires at midnight UTC after a reboot: departure-day reports can be recovered the following day, and the exact aircraft/Airframes flight-instance lock is persisted. Recent reports keep that same instance active beyond the discovery window without switching to the next rotation.

- The flight globe now reuses the radar aircraft sprite, degree-based track rotations, icon sizing and estimate tint instead of a separate vector silhouette.

- Added an optional independently deployable Cloudflare Worker/KV relay and mobile flight-control page. Per-module editor/device credentials stay out of the repository and generic firmware. The module validates HTTPS certificates, applies only flight settings, rejects older command versions, preserves local configuration while offline, and reports receipt separately from flight-data availability.
- Follow mode now continues estimated movement beyond 15 minutes with age-based approximation labels, an age-guide halo, pinch and button globe zoom up to 8x, and a glass-cockpit layout with ground-speed/altitude tapes, track ribbon, forward-city tags and nearest-city context. Historical altitude stays explicitly marked LAST.

- Guarded the SDK's DNS-cache clearing with the TCP/IP core lock, preventing a startup assertion when an HTTPS lookup cancels a pending NTP request.
- Follow mode now uses Airframes position reports at three-minute intervals with a locally configured API key, persistent cooldowns, exact flight-instance locking and a labelled spherical movement estimate. Motion comes from timestamped reports; amber dotted projections pause after 15 minutes and new observations correct the display smoothly.
- Follow mode distinguishes a successful lookup with no position from the initial flight search, and can acquire an ADS-C report by commercial flight identifier before the first ADS-B detection. Ambiguous aircraft, report timestamps and free quotas remain checked.
- Added a free follow-flight prototype: saved traveller/flight/UTC-day settings, a round globe following the aircraft, synthetic cockpit with forward city labels, automatic opening on fresh airborne data, and an ADS-C fallback when available within anonymous quotas. Internet remote setup and confirmed arrival/ETA remain future work; see `docs/follow-flight.md`.
- Public beta firmware for the ESP32-S3 N8R8 2.8-inch round capacitive-touch display.
- Includes live aircraft providers, radar UI, aircraft details, airport markers, map line rendering, Wi-Fi setup, and web control panel.
- Repository cleaned for public use with one latest firmware binary in `releases/`.
