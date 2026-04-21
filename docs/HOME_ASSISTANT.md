# Adding the bed to Home Assistant

This guide covers everything from "I have a flashed ESP32 powered up
on my nightstand" to "I have a working press-and-hold dashboard."

## 1. Add the device to Home Assistant

Home Assistant ships a built-in **ESPHome** integration. You do **not**
need HACS, and you do **not** need any custom Python.

1. Open **Settings → Devices & Services**.
2. Either accept the auto-discovery prompt for `espbedleft` (or
   whatever you set `device_name:` to), **or** click
   **Add Integration → ESPHome** and enter the host:
   - **Host:** `espbedleft.local` (or the IP address)
   - **Port:** `6053`
3. When prompted for the encryption key, paste the value of
   `api_encryption_key` from your `secrets.yaml`.
4. The bed appears as one device. Click into it — you'll see all the
   switches, buttons, selects, sensors, and the motion-duration
   slider.

If you have multiple beds (left + right), repeat for each one.

## 2. Verify the entities

You should see at minimum:

- **Switches**
  - `switch.<device>_bed_bluetooth_connection`
  - `switch.<device>_bed_preset_anti_snore`
  - `switch.<device>_bed_massage_wave_mode_toggle`
  - `switch.<device>_bed_massage_power_toggle`
  - `switch.<device>_bed_under_bed_lights`
- **Buttons**
  - `button.<device>_bed_preset_flat`
  - `button.<device>_bed_preset_zero_g`
  - `button.<device>_bed_preset_memory_1` … `_memory_4`
  - `button.<device>_bed_save_to_memory_1` … `_memory_4`
  - `button.<device>_bed_head_up` / `_head_down` / `_foot_up` /
    `_foot_down` / `_stop`
- **Selects**
  - `select.<device>_bed_massage_head` (Off / Low / Medium / High)
  - `select.<device>_bed_massage_foot`
- **Number**
  - `number.<device>_bed_motion_duration` (0.2 – 10 s)
- **Sensors / text sensors**
  - `sensor.<device>_bed_controller_uptime`
  - `sensor.<device>_bed_controller_wifi_rssi`
  - `text_sensor.<device>_bed_controller_ip_address`
  - `text_sensor.<device>_bed_controller_ssid`
  - `binary_sensor.<device>_bed_bt_connected` (or `_ble_connected`)

If any of these are missing, look at the **diagnostic** section of the
device card — Home Assistant hides diagnostic entities by default.

## 3. Auto-connect on demand

You do **not** need to press "Bluetooth Connect" before using the bed.
Every command script in the firmware first invokes the
`ensure_bt_connected` helper, which:

1. Calls `connect()` on the bed if the link is down (no-op if up).
2. Waits up to 8 seconds for the link to come up.
3. Then issues the command.

The dedicated **Bluetooth Connection** switch is only there for manual
override / debugging.

## 4. Motion duration slider

Adjustable beds need to move for ~1 second per "tap" to be useful, but
some users prefer shorter or longer steps. The
`number.<device>_bed_motion_duration` slider controls that:

| Value | What happens |
|---|---|
| 0.2 s | Tiny micro-adjustments — useful for fine pillow positioning. |
| 1.0 s (default) | One "press" of the wired remote. |
| 2.0 – 5.0 s | Long sustained motion. Equivalent to holding the wired remote. |
| 10.0 s | Maximum continuous run; the bed will then halt. |

The Stop button always cancels in-flight motion immediately.

## 5. Importing the dashboard

The repository ships a ready-made Lovelace dashboard at
[`home-assistant/dashboards/bed-control.yaml`](../home-assistant/dashboards/bed-control.yaml).

It uses **only stock Home Assistant cards** (no HACS) and includes:

- Status row: BT link state + uptime
- Preset grid: Flat, Zero-G, Anti-Snore, Memory 1-4
- Motion pad: tap = 1× the slider duration; **press-and-hold (~0.5 s)
  = 5 × the slider duration** for sustained motion
- Massage controls: head + foot dropdowns, wave + power toggles
- Lights toggle
- Motion duration slider

To install:

1. **Settings → Dashboards → Add dashboard → New dashboard from scratch
   → Show in sidebar**.
2. Open the new dashboard, click the menu (⋮) → **Edit dashboard**,
   then again click ⋮ → **Raw configuration editor**.
3. Paste the contents of `home-assistant/dashboards/bed-control.yaml`.
4. Save.

If you want to use the dashboard against an entity that has a different
device prefix (e.g. `bed_right` instead of `espbedleft`), do a
find-and-replace on the entity IDs.

## 6. Making it really nice (optional)

A few suggestions:

- Pin the dashboard as a Companion App home screen on a phone left on
  the nightstand.
- Build a HA automation that runs `select.<device>_bed_massage_head` =
  `"Off"` and `_foot` = `"Off"` after 30 minutes, so the massage
  doesn't run all night.
- Use `binary_sensor.<device>_bed_bt_connected` in the HA frontend
  status bar so you can see at a glance if the link drops.
