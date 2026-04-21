# Hardware

## Bill of materials

| Item | Recommended part | Notes |
|---|---|---|
| ESP32 (Classic BT variant) | **M5Stack ATOM Lite** (`SKU C008`) | Required for the Bluegiga `88:6B:0F` Prodigy 2.0 boxes — these speak BR/EDR and need the original ESP32 radio. |
| ESP32 (BLE Okin variant)  | **M5Stack NanoC6** (`SKU K137`) | Cheaper / lower-power; works with the Okin and Reverie BLE bases. |
| USB cable | USB-C, ≥ 1 m | The ATOM Lite uses USB-C; some older revisions are USB-A. |
| Power | 5 V, ≥ 500 mA USB power | Any phone charger works. The ATOM Lite peaks at ~250 mA when both BT + WiFi are TXing. |

The radios on both boards have ~5 m of usable range through bedroom
walls. If the bed is in another room from the AP, place the ESP32 on
the same nightstand or under-bed shelf as the bed's control box.

## Mounting

For tidy installation:

- 3M VHB tape on the back of the ATOM Lite is enough — it weighs ~12 g.
- Avoid putting it inside a metal nightstand drawer; both BT and WiFi
  will degrade.
- Keep it ≥ 30 cm from the bed's motor — the motor is electrically
  noisy at startup and can reset the ESP32 if it's right on top.

## Per-bed wiring

There is no wiring required between the ESP32 and the bed itself. The
ESP32 communicates with the bed's existing under-bed Bluetooth module
wirelessly. You only need to power the ESP32 from any USB charger.

```text
                 ┌──────────────┐
                 │ Home         │
                 │ Assistant    │
                 └──────┬───────┘
                        │ ESPHome API (TCP 6053, encrypted)
                        │
   ┌─────────────┐   WiFi   ┌──────────────┐    Bluetooth (Classic SPP
   │ WiFi access │ ───────► │  M5Stack     │ ──── or BLE GATT) ─────► ┌─────────────┐
   │ point       │          │  ESP32 board │                          │  Bed control│
   └─────────────┘          └──────────────┘                          │  box        │
                                                                       └─────────────┘
                                                                              │
                                                                       ┌──────┴──────┐
                                                                       │ Adjustable  │
                                                                       │ bed motors  │
                                                                       └─────────────┘
```

## Pairing the bed (BT Classic boxes)

The Bluegiga BT Classic Prodigy 2.0 boxes accept exactly **one**
bonded device at a time. Before flashing the ESP32:

1. Make sure no phones or remotes are currently paired with the bed.
   If the manufacturer app is installed, unpair from inside the app
   first.
2. Unplug the bed from the wall socket for **60 seconds**, then plug
   it back in.
3. Within ~2 minutes, the bed advertises with default PIN `4321`.
4. Flash the ESP32 with the example YAML pre-filled with your bed's
   MAC address — it will discover the bed and complete the bond
   automatically. The status LED will go green when the bond is
   established.

## Pairing the bed (BLE Okin / Reverie boxes)

BLE bases do not bond — they advertise continuously and accept any
client. The ESPHome `ble_client` component will connect on first boot
without any manual pairing step.
