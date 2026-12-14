# Security

Desktop Airspace is designed for local administration only.

- The control panel and firmware upload are intentionally available without authentication on the user's trusted local network, over HTTP. This is a hobby display, not operational aviation equipment.
- The setup hotspot opens only through a physical action on the radar's Setup screen. It closes when a station connection succeeds or five minutes after activation, including sessions with connected clients. Boot, disconnection, retries and failed credentials do not open it automatically.
- Saved Wi-Fi passwords, Geoapify keys and admin password hashes are omitted from status, settings, preference exports and diagnostics. Exported preferences are not complete credential backups. Configuration remains stored locally on the device; this change does not enable flash encryption or Secure Boot.
- ArduinoJson is pinned to the security-patched 7.2.2 release.
- External HTTPS clients retain their existing certificate policy; the project does not currently verify server certificates. Firmware upload does not require a signed image or physical confirmation.
- No Internet administration service, port forwarding or remote tunnel is configured by the firmware. Router exposure is outside its control.

Report vulnerabilities privately to the project owner before public disclosure.
