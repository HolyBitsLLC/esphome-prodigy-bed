# Troubleshooting

## Status LED is red

The ESP32 has not associated with WiFi.

- Confirm `wifi_ssid` and `wifi_password` in `secrets.yaml` are correct.
- The fallback AP `<device_name> Fallback` (default password set in
  `secrets.yaml :: wifi_ap_password`) is also up — connect to it with
  a phone to verify the device is at least booting.
- ESP32 + Bluetooth coexistence requires **2.4 GHz**. If your AP is
  5 GHz only, BT will work but WiFi will not.

## Status LED is orange

WiFi is up but the device cannot reach Home Assistant's API
(TCP 6053).

- Confirm Home Assistant is running.
- Confirm the encryption key in HA matches `api_encryption_key`
  in `secrets.yaml`.
- A firewall between the IoT VLAN and the HA VLAN may be blocking
  TCP 6053 — open it both directions.

## Status LED is yellow

WiFi + HA API are fine, but the bed Bluetooth link is not connected.

### BT Classic variant

- Bond is gone. Unplug the bed for 60 seconds, plug back in, and the
  ESP32 should re-bond automatically using PIN `4321`.
- The Prodigy 2.0 bonds with **only one device at a time**. If a phone
  app or remote re-bonded with the bed, unpair it from the phone and
  reboot the ESP32 (single-press the side button, or
  `button.press: restart`).

### BLE variant

- The Okin / Reverie BLE module advertises continuously. If the LED
  stays yellow for > 30 s, double-check the `bed_mac` in your device
  YAML.
- Run `python3 scripts/discover_bed.py` from a host with Bluetooth and
  confirm the bed actually appears in the scan.

## Bluetooth pairing

For the BT Classic Bluegiga `88:6B:0F` boxes:

1. Unpair the bed from any phone, tablet, or wired remote that
   currently owns the bond.
2. Unplug the bed from mains power for **60 seconds**. This force-
   resets the BT module and clears the bond.
3. Plug back in. The blue BT LED on the under-bed control box will
   blink slowly while it advertises.
4. Boot the ESP32. It will discover the bed, request bond using PIN
   `4321`, and the status LED will go green.

If the bond never completes:

- Double-check the MAC in your device YAML matches what
  `discover_bed.sh` shows.
- Make sure you're using the **ATOM Lite** (original ESP32) and not the
  NanoC6 — the NanoC6 has no Classic BT radio.

## "Cannot send keycode — not connected" log spam

This means a HA command was issued before the BT link came up. The
firmware will retry the connection automatically; the warning is
informational. If it persists for more than 10 seconds, the bed is
either powered off or the bond is broken (see above).

## Motion is too short / too long

Adjust **`number.<device>_bed_motion_duration`** in Home Assistant.
The default is 1.0 second per tap; valid range is 0.2 s – 10 s.

If you want sustained motion, use the dashboard included in
[`home-assistant/dashboards/bed-control.yaml`](../home-assistant/dashboards/bed-control.yaml)
— its motion pad triggers a 5 × longer movement on press-and-hold.

## OTA update fails

- The ESP32 must be reachable on its WiFi IP from the host running
  `esphome run`.
- Confirm `ota_password` in `secrets.yaml` matches the value used at
  the original flash.
- If the device is wedged, plug it back into USB and reflash via the
  serial port.

## Where to look at logs

```bash
# Live serial logs
esphome logs bed-classic-left.example.yaml --device /dev/ttyUSB0

# Live OTA logs (over WiFi, after first flash)
esphome logs bed-classic-left.example.yaml

# Native ESPHome integration logs in HA
Developer Tools → Logs → search "esphome"
```
