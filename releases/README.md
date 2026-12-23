# Latest firmware: r53

- Revision: `layered-r53-settings-assistant`
- Hardware: Spotpear ESP32-S3 N8R8, 2.8-inch round touch display
- Application image: [`firmware.bin`](firmware.bin)
- SHA-256: [`SHA256SUMS.txt`](SHA256SUMS.txt)

This firmware includes the grouped phone configuration, first-run assistant,
Airframes key entry and the shared three-minute flight request interval.
The image is the same one validated and installed by OTA on the reference radar.

Use the existing local panel’s firmware update to preserve settings and the
installed Atlas texture. Configure your own keys after a fresh installation.
For the optional offline globe texture, see [Atlas installation](../assets/flight/README.md).

Validation: 173 firmware/tools tests, seven browser scenarios, build success,
and verified device reboot with the 80 existing preference fields preserved.
See [phone setup](../docs/phone-setup.md) and [security](../SECURITY.md).
