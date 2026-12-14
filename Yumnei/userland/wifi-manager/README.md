# Yumnei Wi-Fi manager

`tools/wifi-manager.py` provides the first profile-store utility:
`add SSID`, `list`, and `remove SSID`. Passphrases are entered without
terminal echo and profile files are written with mode 0600.

This is profile configuration only. It does not scan, associate, authenticate,
or transmit packets. Those operations require the kernel network stack, a
supported wireless chipset driver, firmware, and a WPA2/WPA3 supplicant
integrated with the native network service. No universal chipset support is
claimed.
