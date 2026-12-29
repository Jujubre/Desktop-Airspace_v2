# Desktop Airspace

Desktop Airspace turns an ESP32-S3 round touch display into a small live **aircraft radar desktop gadget**. It shows nearby aircraft over a static map, radar range controls, aircraft trails, airport markers, and a touch details page with flight/aircraft information.

The idea came from looking at existing aircraft-radar display projects: some were very simple and hobby-looking, while others were polished but expensive. This project aims for the middle point: good-looking, useful, and affordable.

<p align="left">
  <img src="docs/assets/IMG_3770.jpg" alt="S1" width="400">
</p>



## Phone configuration

Open the address shown on the radar from a phone on the same Wi-Fi. The French panel has separate **Accueil**, **Connexion**, **Radar**, **Cartes**, **Suivi de vol**, **Affichage**, and **Appareil** sections. Existing settings remain in place. Radar and display changes save only the section you edit; Wi-Fi, location, API keys and flights have explicit save buttons.

A new module opens a first-run assistant: Wi-Fi → confirmed installation location → optional Geoapify map key → optional Airframes key → optional flight → summary. You can skip the optional services, pause, resume or relaunch it from Accueil. Its completion is saved on the device. Existing configured modules open the overview instead of being forced through onboarding. The phone may need to rejoin the home Wi-Fi and use the address shown on the radar after the setup hotspot closes.

**Cartes** and **Suivi de vol** include beginner account/key creation guides with direct official links. Flight controls stay unavailable until an Airframes key is saved; the key is not claimed valid until a real provider request succeeds. Key values never return in status or backups. See [phone setup behavior and validation](docs/phone-setup.md).

## Hardware

The default PlatformIO target is the [Waveshare ESP32-S3-Touch-LCD-2.8C](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C) (N16R8). It uses the TCA9554 for LCD selection and touch reset. The firmware keeps the existing 8 MB partition layout on the 16 MB chip.

The Spotpear 2.8D target uses this board:

- [ESP32-S3 LCD Driver Board / 2.8 captive touchscreen](https://he.aliexpress.com/item/1005007354066395.html)

Choose the N8R8 2.8-inch round capacitive touch variant:<br>
<img src="docs/assets/hardware-variant.png" alt="S4" width="400">


Optional:

- **3D print a table mount.** Due to the [original model's](https://makerworld.com/en/models/2872376-esp32-plane-radar-live-ads-b-on-a-round-display#profileId-3207083) license, I cannot redistribute the modified version I created for the display used in this project. You can either modify the original model yourself or, even better, contribute a brand-new enclosure design to the project.

## Install Firmware

### Waveshare 2.8C (default)

Connect the board by USB and run this command from the project root with PlatformIO installed:

```bash
pio run -t upload
```

PlatformIO detects the port automatically. If several boards are connected, use `pio device list` and add `--upload-port <port>`. Back up other firmware before the first flash because this command writes the project partition table.

For an OTA update on an existing Waveshare installation, run `pio run` and select `.pio/build/waveshare_s3_touch_lcd_28c/firmware.bin` in the local panel. The web installer and `releases/firmware.bin` target Spotpear only.

### Spotpear 2.8D

To flash from source, run `pio run -e spotpear_s3_touch_lcd_28d -t upload --upload-port <port>`.

Download the latest firmware binary:

[`releases/firmware.bin`](releases/firmware.bin)

Then flash it with `esptool.py`.

1. Install [Python 3](https://www.python.org/downloads/)
2. Once Python is installed, install esptool:

```bash
python -m pip install esptool
```

3. Connect the radar board to your computer with USB-C.
4. Put the board into boot mode (there are only 2 buttons on the board, one for BOOT and one for RESET):

- Hold **BOOT**.
- Tap **RESET** once.
- Release **BOOT**.

5. Find the serial port:

- Windows: check Device Manager, usually `COM15`, `COM7`, etc.
- macOS: usually `/dev/cu.usbmodem*` or `/dev/cu.usbserial*`.
- Linux: usually `/dev/ttyUSB0` or `/dev/ttyACM0`.

6. Flash the firmware (replace YOUR_PORT with the USB port you are using):

```bash
python -m esptool --chip esp32s3 --port YOUR_PORT --baud 921600 write_flash 0x10000 firmware.bin
```

7. Press **RESET** after flashing.

The screen should boot into Desktop Airspace.

## First Setup

1. Tap **Activer Wi-Fi radar**. Scan the first QR code to join **DesktopAirspace-Setup**. Accept the phone’s option to stay connected without internet.
2. As soon as a phone joins, the radar displays the setup page QR code. Scan it or open **http://192.168.4.1/**. Choose the home 2.4 GHz Wi-Fi, tap **Suivant**, then **Enregistrer et connecter** to confirm the network change.
3. The phone may close the sign-in window when the setup hotspot shuts down. Join the home Wi-Fi, then scan the new QR code on the radar to resume in your browser. You can also type the displayed address into Safari or Chrome.
4. Select **Terminer la configuration** to return to the radar.

If the phone leaves before the radar connects at home, the first QR code returns. The open hotspot expires after five minutes. Tap the screen to start another session. The radar retries saved credentials after a restart or network outage and displays its current local URL until setup is complete. Existing configured devices keep their normal Setup menu. See [phone setup](docs/phone-setup.md).

### Follow a flight: Where in the Air is...?

The optional **Atlas naturel** globe uses an offline Natural Earth II texture. After installing the firmware, run `python tools/install_flight_atlas.py http://LOCAL-DEVICE-IP` and restart the module. See [texture, public-domain data and reproducible installation](assets/flight/README.md). OTA updates preserve the texture and settings.

The new prototype follows one flight worldwide using free public sources, independently of the local radar radius. In the local phone panel, open **Suivi de vol**, configure Airframes first, then enter the traveller name, flight number and **UTC departure day** and choose **Enregistrer le vol**. An optional radio callsign override handles flight numbers that cannot be resolved automatically.

Swipe right from the radar to open follow mode, tap to switch between the round globe and synthetic cockpit, and swipe left or tap **Back to radar** to return. The globe follows the aircraft, keeps north up, and hides the far side of the Earth; it handles polar and Pacific flights without a flat-map seam. Automatic opening accepts recent airborne reports or plausible motion inferred from them. Position age and source remain visible. Estimated movement is labelled and drawn with a dotted amber segment; it continues with an approximate label after 15 minutes and a very approximate label after an hour. An expanding halo indicates age, not a guaranteed error radius. Pinch or tap +/− to zoom the globe from 1x to 8x. The glass cockpit uses a simulated horizon, ground-speed/altitude tapes, a track ribbon and city/distance labels. Historical altitude is marked LAST with its age; missing altitude stays unavailable. Speed inferred from two reports is labelled DERIVED. Reference airports are not a confirmed itinerary.

Positions use the [Airframes API](https://docs.airframes.io/api/) with your own API key at most once every three minutes, with a persistent cooldown and longer waits on errors or provider limits. Several reports are retrieved together to infer motion despite duplicate receiver reports. Configure a dedicated Airframes key from the local phone panel under **Suivi de vol → Connecter Airframes**. Message searches currently require **Full access** scope because they use POST. The key is stored on the device, sent only to Airframes over certificate-verified HTTPS, and excluded from public responses, preference exports and the Internet relay. An empty field preserves it; use **Retirer la clé enregistrée** and save to delete it. Without a key, tracking waits for configuration. A single continuously running module makes at most 480 requests per 24 hours, within the current free 500/day account allowance if other clients do not consume it. No paid subscription is required for that usage. Availability over oceans depends on community data; continuous coverage is not guaranteed. Confirmed schedules and authoritative ETA are not implemented. When Airframes confirms arrival for the exact tracked journey, the module disables its tracking, remembers completion and returns the flight screen to radar. See [API comparison, operating limits and validation](docs/follow-flight.md).

### Change a flight from another location

The optional [remote-control relay and phone page](remote-control/README.md) let you change the traveller name, flight number, UTC day and tracking activation while the radar is on another Wi-Fi network. Each person deploys the relay on **their own Cloudflare account** and pairs their own module once. The public repository and generic firmware contain no maintainer account, backend address or access key. Basic local radar use does not require the relay.

The device checks its relay every minute over authenticated HTTPS and keeps its settings while offline. The phone distinguishes settings saved at the relay from settings received by the module. The relay has separate editor/device access, bounded commands and a reproducible deployment guide. Operator-only configuration and private pairing files are ignored by Git. See [the setup guide](remote-control/README.md) and [security notes](SECURITY.md).

### Map API Key

Desktop Airspace uses [Geoapify](https://myprojects.geoapify.com/register) for the radar map background and airport markers.

To enable it:

1. Create a free Geoapify account and a project; its **API keys** tab contains the generated key.
2. Open **Cartes** in the radar’s local panel.
3. Paste the key and choose **Enregistrer la clé de carte**. The panel also includes the complete beginner guide.

## Use

- Swipe down from the upper part of the screen to open **Setup** (also available from aircraft details).
- The hotspot is off at boot, including first boot and failed saved Wi-Fi connections. After initial setup, tap **Start setup Wi-Fi** on the radar screen to open **DesktopAirspace-Setup**, then configure Wi-Fi, location, or preferences from your phone. A countdown shows the remaining session time.
- At first setup, the hotspot can stay open for up to six seconds after Wi-Fi connects to deliver the new address. All sessions end within five minutes of activation. Only another tap on the radar can reopen it. Tap **Stop setup Wi-Fi** to close it early. **Retry saved Wi-Fi** tries the saved connection without opening a hotspot. **Back** returns to the radar while an already activated session keeps its original deadline.
- The web panel and preference exports never return saved Wi-Fi passwords, Geoapify keys or admin password hashes. The Geoapify field is masked and stays blank; **Save API key** replaces it, leaving it blank preserves the saved key, and **Remove saved Geoapify key** explicitly clears it. Preference backups omit credentials; importing one preserves existing device credentials, while a different device needs them entered again.
- Pinch with **two fingers** on the radar: spread to zoom in, bring them together to zoom out. A **ZOOM … NM/KM** indicator previews the chosen range. The range changes only after both fingers lift, in 5 NM steps between 5 and 320 NM; it is saved once per completed gesture. A third contact, a palm or interrupted contact tracking cancels the zoom. Multitouch does not activate aircraft or page controls.
- The cached map is immediately rescaled to match the new aircraft/ring scale while the replacement map downloads. Newly uncovered areas stay blank until that image arrives. The new map is decoded separately, keeping the displayed image stable during loading.
- The range label at the bottom is informational: tapping or holding it has no action. On-screen zoom is controlled only by two-finger pinching.
- In the web panel, use **Preferences → Highlight aircraft** to enter a callsign, ICAO hex code, or registration (up to 10 characters), and choose **Aircraft Highlight Color**. Matching ignores case and surrounding spaces. Clear the identifier to disable highlighting. Emergency and stale-aircraft colors retain priority.
- Swipe **left** on the radar to open the weather screen to its right; swipe **right** to return. The weather page uses the radar's configured latitude/longitude to select the nearest available METAR observation and TAF forecast within 150 NM. The two station codes and distances are shown separately.
- Weather descriptions are in English, with icons for clear sky, clouds, rain, snow, thunderstorms, fog and freezing rain. The overview emphasizes wind/gusts, visibility in statute miles, ceiling in feet AGL and flight category; the condition icon/description and temperature use a smaller secondary line. TAF groups appear two at a time with wind, visibility and ceiling values, including TEMPO/PROB groups. Swipe up/down on the overview to see more forecast periods. Graphic times use the configured IANA time zone (Setup → Time Zone, e.g. America/Montreal), with daylight-saving rules and an EST/EDT-style label. Unknown zone names explicitly fall back to UTC.
- Tap **METAR** or **TAF** for the full bulletin. Coded reports retain their original UTC/Zulu times and text, with colors for wind (cyan), visibility (green), cloud/ceiling groups (amber), weather (coral), time (blue), pressure (purple), and forecast changes (pink); remarks are muted. A color legend appears above the report. Use **PREV/NEXT**, or swipe vertically, to read additional pages; **BACK** returns to the weather overview. Swipe right from either view to return to the radar.
- Weather refreshes in the background every 10 minutes (failed updates retry after one minute), with no API key required. Missing reports, failed updates, offline cached reports, METAR observations older than 90 minutes and expired TAFs are identified on screen. Changing the radar location clears the previous area's weather.
- Swipe **left again from Weather** to open **Local briefing**; swipe **right** to return to Weather, then right again for Radar. The PIREP and SIGMET tabs use the same configured radar position and a fixed **150 NM** radius, independent of map zoom. PIREPs cover the last six hours; SIGMETs are selected by the distance to their reported area or line, including areas that contain the radar even when their vertices are outside the radius.
- Horizontal navigation wraps in both directions: **Radar → Weather → Local briefing → Radar** when swiping left, and the reverse when swiping right. Swipe down opens Setup from any main screen.
- Briefing cards emphasize the reported phenomenon/intensity, altitude, distance and observation age or validity period. All graphical timestamps use the configured local time zone. Tap a card for the original coded report, retaining its original UTC text; use **PREV/NEXT** or vertical swipes for longer lists and bulletins. **BACK** returns to the list.
- Briefing products refresh separately every five minutes, retry failures after one minute, and share the existing background network queue. Failed updates retain the previous reports with an explicit saved-data status; expired SIGMETs and PIREPs older than six hours disappear from the current list. A successful empty result is distinguished from an update failure. Counts represent at most eight stored reports per product; additional reports at the source, source limits, decoding omissions and truncated text are identified.
- Data comes from the public [Aviation Weather Center API](https://aviationweather.gov/data/api/) (`pirep` and the combined `sigmet` endpoint), without a new API key. Québec PIREPs and Montréal FIR SIGMETs were confirmed in source samples on 17 December 2026; PIREP coverage is primarily US/North Atlantic and varies by location and reporting activity. A Montréal FIR SIGMET is not automatically local to Montréal city. No NOTAM feed is included.
- Tap an aircraft to open its details page.
- Use the dismiss button/text on the details page to return to the radar.

### Moving to another Wi-Fi network

If the saved network cannot connect for 30 seconds (at boot or after a disconnection), the radar opens the Setup screen while keeping the hotspot off. Saved network retries continue in the background. With no saved network, the Setup screen opens immediately; it still requires a physical tap to activate the hotspot.

1. Swipe down on the radar and tap **Start setup Wi-Fi**, then connect your phone to **DesktopAirspace-Setup**. It has no password; accept your phone's option to stay connected without internet. The session lasts at most five minutes.
2. Open **http://192.168.4.1** in your browser, or the setup address shown on the radar screen.
3. In **Setup**, choose or enter the new Wi-Fi name, enter its password (leave blank for an open network), and press **Save Wi-Fi**. Saved credentials apply within about a second without rebooting. If connection fails, Setup returns after 30 seconds.
4. Update latitude/longitude with **Apply Location** if you moved the radar. Other app options are in **Preferences**.

Starting setup does not erase your location, API key, or display preferences. Internet radar updates pause during setup until the radar connects to a network again. Wi-Fi scans in the browser may briefly interrupt the setup connection; you can enter the network name manually.

When the new Wi-Fi connects, the hotspot closes immediately. Join the same Wi-Fi on your phone and use the radar's station address for further preferences. If setup times out, activate a new session on the radar screen.

The round map uses a cropped center from a larger image, with its scale matched to the radar range. Map credits are available in Setup and at the bottom of the web control panel.

These controls require firmware built from this source. The checked-in `releases/firmware.bin` is not automatically updated by source changes.

## Notes

- Aircraft and route data depend on public/open data providers, Wi-Fi quality, and local ADS-B coverage.
- Some aircraft may not expose full route, airline, model, or callsign information.
- Downloading a new map requires a valid Geoapify API key and internet access. The last successful map is kept on the device and restored at startup; changing location, range or style requests a matching map.
- Public aviation providers may have rate limits, availability limits, or non-commercial terms. Review each provider's terms before redistribution or public deployment.
- This is a personal/open hobby project, not certified aviation equipment.
- Works with user-entered coordinates worldwide where public aircraft data providers and map data are available. If map data is unavailable, the radar can still show aircraft over the radar display.

## How It Works

- The ESP32-S3 connects to Wi-Fi and polls public aircraft data providers for aircraft near the configured latitude/longitude and range.
- Provider mode can be automatic or manually selected. Current providers include ADSB.lol, ADSB.fi, Airplanes.live, OpenSky, and an optional local Dump1090/Tar1090-style receiver URL.
- Aircraft from multiple providers are merged by ICAO address, filtered by range and ground/airborne setting, and their positions are interpolated between provider updates. Moving targets continue advancing during interpolation; delayed fixes and page transitions preserve motion continuity without rewinding an aircraft along its reported heading.
- Time-zone rules are bundled from IANA tzdata; regenerate the lookup with `python3 tools/generate_time_zones.py` after time-zone rule changes.
- The RGB display build pins Arduino-ESP32 3.2.0 with the matching high-performance SDK. PSRAM XIP, 64-byte cache lines and two internal DMA bounce buffers keep scanout independent of map decoding and flash cache writes. Keep the SDK package override in `platformio.ini`; a standard SDK without these options is rejected at build time. Large TLS allocations prefer PSRAM so the DMA buffers keep their internal SRAM reserve; network admission checks both memory pools.
- The sweep follows LCD refresh timing. Aircraft scenes are prepared one aircraft at a time and applied in short image bands, so a busy sky does not require one large redraw during a sweep frame. Initial map decoding and rebuilding can still briefly pause animation.
- Aircraft sprite rows omit fully transparent margins; all 112 source orientations are checked against hashes of their original visible pixels.
- Map images and airport points are prepared offscreen, then published together. The UI refreshes its projections in that same revision, avoiding a delayed second redraw when airport data arrives.
- Raster cache writes use 4 KiB chunks with scheduler breaks so flash erases cannot monopolize a long filesystem write and block the web server watchdog.
- Noninterlaced map PNGs reuse their scanline storage and read native RGB/RGBA pixels directly before RGB565 conversion. This avoids full-image copies and late inflater growth with PSRAM XIP enabled. Weather and briefing TLS reads, JSON parsing and briefing selection periodically block for one tick so background work cannot starve the idle watchdog.
- The map layer uses Geoapify static map images. Map style and brightness can be changed in the control panel. The local raster cache includes airport markers and verifies its dimensions, metadata and checksum before use. Incomplete or corrupt cache files fall back to a fresh download.
- Airport markers are fetched from Geoapify Places and drawn by the firmware over the map.
- Some public aircraft feeds drop accented letters from operator names. For Canadian aircraft, names can be restored from a bundled Transport Canada registry snapshot when both the Mode-S identifier and the complete remaining name match. This snapshot contains only active entity names, without individual owners or addresses. Regenerate it with `python3 tools/generate_canadian_operators.py /path/to/ccarcsdb.zip` using the [Canadian Civil Aircraft Register download](https://wwwapps.tc.gc.ca/Saf-Sec-Sur/2/CCARCS-RIACC/download/ccarcsdb.zip).
- Tapping an aircraft opens a details page. Route and airline enrichment is fetched on demand from ADSBDB by callsign. The selected lookup takes priority over optional provider fallbacks and background map/weather work. It uses a single-aircraft snapshot to preserve TLS memory headroom.
- Route outcomes are cached: available routes for 6 hours, unknown routes for 30 minutes, temporary failures for 30 seconds. Missing airline names do not invalidate a known origin/destination. A callsign change clears the previous flight's route; late responses cannot attach it to the new flight.
- Aircraft details distinguish **WAITING NETWORK**, **LOADING...**, **NOT AVAILABLE**, **RETRY LATER**, **NO CALLSIGN**, and **OFFLINE**. A loading message changes to **RETRY LATER** after 8 seconds; the first lookup still depends on DNS, network availability and the external service. TCP and TLS handshake timeouts are explicitly set so a TLS stall cannot occupy the connection for its former 120-second default.
- Traffic providers use HTTPS and HTTP/1.1, decoding chunked responses as a stream. Temporary empty TLS reads wait for the configured timeout instead of truncating aircraft JSON; stalled connections close cleanly.
- The web control panel is served directly by the device and is used for Wi-Fi, location, range, provider, map, and styling settings.

## License

Personal use is allowed. Contributions are welcome.

Commercial use, resale, paid hosting, paid redistribution, or use in a commercial product/service is not allowed without written permission from the project owner.

## Third-Party Licenses

This project uses third-party open-source libraries, tools, and public data sources, including PlatformIO, Arduino ESP32, ArduinoJson, ESP Async WebServer, AsyncTCP, LittleFS, LodePNG, Geoapify, ADSB.lol, ADSB.fi, Airplanes.live, OpenSky, ADSBDB, and optional local Dump1090/Tar1090-style receivers.

Each third-party dependency remains under its own license. Before redistributing firmware, binaries, or modified source, review the dependency manifests and source packages for their full license terms.
