# Status LED reference

Both the **M5Stack ATOM Lite** and the **M5Stack NanoC6** have a single
addressable RGB LED on top of the case. The firmware uses it as a
live health indicator so you can debug pairing and connectivity at a
glance, without opening the Home Assistant UI.

The LED is intentionally dimmed to ~30 % brightness — it is meant to
sit on a nightstand and not light up your bedroom.

## Colour reference

| Colour | Meaning | What to do |
|---|---|---|
| 🔴 **Red** (solid) | No WiFi association. | Check 2.4 GHz SSID + password in `secrets.yaml`. The fallback AP `<device_name> Fallback` is up — connect to it to reflash. |
| 🟠 **Orange** (solid) | WiFi connected, but Home Assistant API not reachable. | HA is down, the encryption key in `secrets.yaml` is wrong, or a firewall is blocking TCP 6053. |
| 🟡 **Yellow** (solid) | WiFi + HA API are up, but the bed's Bluetooth link is not connected. | Either the bed is asleep / unplugged, the MAC in your device YAML is wrong, or the bed has not been paired yet — see [TROUBLESHOOTING.md](TROUBLESHOOTING.md#bluetooth-pairing). |
| 🟢 **Green** (solid) | Everything healthy: WiFi + HA API + Bluetooth to the bed all up. | You're good. |

The state machine is re-evaluated every 2 seconds, so any drop will be
visible within ~2 s.

## Onboard button (ATOM Lite + NanoC6)

The single physical button on the side of the device behaves like this:

| Press pattern | Action |
|---|---|
| **Single short press** (< 1 s) | Reboot the device. |
| **Double tap** (two < 0.5 s presses inside 1 s) | Toggle the Bluetooth link to the bed (force-connect or disconnect). |
| **Long press** (> 5 s) | Reboot the device. |

The toggle is useful when the bed has been re-paired with another
device and refuses to connect — a double-tap forces a clean reconnect
attempt.

## Diagnostic entities

In addition to the LED, the firmware publishes the following diagnostic
entities to Home Assistant. They are tagged as "Diagnostic" and so are
hidden by default in the device card; expand the diagnostic section to
see them.

- `binary_sensor.bed_bt_connected` (Classic BT) /
  `binary_sensor.bed_ble_connected` (BLE) — the same signal that drives
  the LED yellow vs green.
- `sensor.<device>_bed_controller_uptime`
- `sensor.<device>_bed_controller_wifi_rssi`
- `text_sensor.<device>_bed_controller_ip_address`
- `text_sensor.<device>_bed_controller_ssid`
- `text_sensor.<device>_esphome_version`
- `text_sensor.<device>_firmware_version`
