# Phone configuration and first-run assistant

The firmware serves the French panel in `firmware/include/web/SettingsPanel.inc` directly from `/`. It needs no browser bundle, external script or hosted UI. Use a phone on the radar's local network and the address shown on its screen.

## Navigation

| Section | Purpose |
| --- | --- |
| Accueil | Configuration summary and assistant entry point |
| Connexion | Wi-Fi, installation location and time zone |
| Radar | Local range, units, provider and optional radar details |
| Cartes | Geoapify account/key guide before map appearance |
| Suivi de vol | Airframes account/key guide before flight fields; optional remote pairing stays in a collapsed advanced section |
| Affichage | Brightness, rotation and text size; spacing and colors are collapsed |
| Appareil | Status, diagnostics, preference backup, firmware update and reset |

Old `#followSettings`, `#setup`, `#preferences` and `#diagnostics` links still select the corresponding functional page. Forms have unique IDs and firmware upload has its own form, outside the preferences form.

## First configuration

The phone assistant shows only the current task. On the setup hotspot, **Suivant** shows the selected network and explains that the phone will disconnect. **Modifier le réseau** returns to the form. Only **Enregistrer et connecter** sends the settings.

The phone may close the sign-in window when the setup hotspot shuts down. Join the home Wi-Fi, then scan the new QR code on the radar to resume in your browser. You can also type the displayed address into Safari or Chrome.

Join **DesktopAirspace-Setup** and accept the phone’s sign-in prompt. If the portal stays closed, scan the QR on the display or open http://192.168.4.1/ in your browser. The phone may close the portal when the hotspot shuts down. Join the home Wi-Fi and scan the new QR to resume.

The radar shows **Étape 1 / 2** until a phone joins its hotspot. Tap **Activer Wi-Fi radar** to start a five-minute session. The first QR code joins the open network. **Étape 2 / 2** replaces it with the local setup URL when a client associates. Losing the last client restores the join code without extending the session.

If the radar loses Wi-Fi, it hides the old address and retries. Reconnection and reboot both restore the current QR code until **Terminer la configuration** succeeds. **Changer Wi-Fi** allows recovery on another network.

A new browser tab or a different IP has its own storage. The assistant checks the connected network and saved location before resuming. It starts with Wi-Fi if disconnected, location if unconfirmed, or the optional steps once both are confirmed.

The assistant follows Wi-Fi → location → optional map key → optional Airframes key → optional flight → summary. It permits completion with neither paid service nor API key. Skipping Airframes skips flight selection. It refuses to advance past Wi-Fi without a confirmed connection to the saved network, or past location without an explicitly saved coordinate pair. Empty coordinates are not treated as zero. A phone-location button explains the manual alternative when geolocation is unavailable on a local HTTP origin.

`setupCompleted` and `locationConfigured` are stored in device configuration. Fresh modules start with both false. Legacy configurations without these fields retain their values and are treated as already configured when a saved Wi-Fi exists. They open the overview and can launch the assistant voluntarily. The current step is stored in session storage without credentials; completion persists on the module. When moving from the setup hotspot to home Wi-Fi, reopen the address shown on the radar; completed Wi-Fi/location steps remain saved on the device.

The server checks connected Wi-Fi and confirmed location before accepting completion. It also refuses a local request to activate flight tracking without an Airframes key. Merely saving a key does not certify its acceptance by the upstream provider.

## Saves and credentials

Radar/display changes send only their section, with explicit `0`/`1` checkbox values. Edits arriving during a save remain queued; failed autosaves retain the draft and offer an explicit retry. Wi-Fi, location, keys and flight details use dedicated save buttons. Refreshing status does not replace drafts. A blank Wi-Fi password preserves the existing password on the same SSID; a different network requires a password or an explicit open-network choice.

Both key guides contain the official account page, button names and copy/paste steps. Keys stay masked, are not supplied by status responses, are excluded from exports and do not pass through the flight-control relay. Airframes needs the documented Full access scope for the POST message search; Geoapify uses the first key generated for a new project. Guides were checked against these primary sources on 2026-12-21:

- [Airframes authentication and scope](https://docs.airframes.io/api/authentication/)
- [Geoapify projects and keys](https://www.geoapify.com/get-started-with-maps-api/)

## Validation

`firmware/tests/test_config_secrets.py` exercises production setup migration/completion and partial toggle parsing, in addition to key redaction. `test_follow_panel.py` retains the production JavaScript draft/save checks. `panel_browser.mjs` loads the actual embedded HTML in Chrome with isolated mock API data and checks desktop/mobile navigation, prerequisite gates, the first-run flow, optional skips, resume/completion, Wi-Fi password preservation, scoped autosaves, queued edits, explicit retry, key drafts and offline behavior. Set `AIRSPACE_PLAYWRIGHT_MODULE` to an installed Playwright module and optionally `AIRSPACE_CHROME` to a Chrome executable, then run `node firmware/tests/panel_browser.mjs /path/to/artifacts`.

Browser fixtures do not prove real account creation, upstream authentication or the phone's physical display. Device installation/runtime and preservation of existing preferences are recorded separately from browser screenshots and native tests.
