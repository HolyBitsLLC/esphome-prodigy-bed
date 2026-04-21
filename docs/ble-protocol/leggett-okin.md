# BLE protocol — Prodigy 2.0 (Okin variant)

**Status**: tested, shipped. Primary protocol used by this repo.

## Identification

Okin control boxes advertise:

| Field                 | Value                                      |
|-----------------------|--------------------------------------------|
| Local name (typical)  | `LP-BLE`, `LP Remote`, `Prodigy`           |
| Manufacturer-data[0]  | `0x58` (X) or `0x43` (C) — both are LP     |
| Manufacturer-data[1]  | `0x50` (P)                                 |
| Manufacturer-data[2+] | little-endian product ID. `5` or `7` = Okin |
| Primary service UUID  | `62741523-52f9-8864-b1ab-3b3a8d65950b`     |

Use `scripts/discover_bed.py` to scan and print this. The `variant`
column will print `okin` if the above service UUID is in the advertising
packet.

## GATT layout

```
service 62741523-52f9-8864-b1ab-3b3a8d65950b
    |
    +-- characteristic 62741525-52f9-8864-b1ab-3b3a8d65950b
        properties: Write Without Response
        mtu: 23 (default ATT MTU; we never exceed 6-byte payloads)
```

There is no notify/indicate path on the Okin variant — state updates
are not reported back. If you need feedback, drive the state estimate
from HA instead of the device (what `ha_entities.yaml` does for the
massage selector).

The control box requires **BLE pairing/bonding** on first connect.
ESPHome's `ble_client` with `auto_connect: true` handles this
automatically using the ESP32's pairing persistence. The pairing key
survives OTA updates because ESPHome stores it in NVS.

## Packet format

Every write is exactly 6 bytes:

```
 byte:   0    1    2    3    4    5
       0x04 0x02 cB3  cB2  cB1  cB0
                  └────────┬──────┘
                   32-bit command, big-endian
```

- `0x04 0x02` is the packet type; never changes.
- `cB3..cB0` encode a 32-bit bitfield. Multiple bits may be OR'd
  together for simultaneous motor actions (head+foot up is
  `MotorHeadUp | MotorFeetUp == 0x05`). Preset bits should NOT be
  combined with motion bits; the controller's firmware treats mixed
  presets + motion as undefined behavior.

## Bit table

Reused from `richardhopton/smartbed-mqtt`, MIT license, file
`src/Common/Commands.ts`:

| Name              | Bit                  | Effect                                      |
|-------------------|----------------------|---------------------------------------------|
| `PresetFlat`      | `0x08000000`         | Flat                                         |
| `PresetZeroG`     | `0x00001000`         | Zero-G                                       |
| `PresetMemory1`   | `0x00002000`         | User preset 1 (often Lounge)                |
| `PresetMemory2`   | `0x00004000`         | User preset 2 (often TV)                    |
| `PresetMemory3`   | `0x00008000`         | User preset 3 (often Anti-Snore)            |
| `PresetMemory4`   | `0x00010000`         | User preset 4                                |
| `MotorHeadUp`     | `0x00000001`         | Head section up while stream is active      |
| `MotorHeadDown`   | `0x00000002`         | Head down                                    |
| `MotorFeetUp`     | `0x00000004`         | Feet up                                      |
| `MotorFeetDown`   | `0x00000008`         | Feet down                                    |
| `MotorTiltUp`     | `0x00000010`         | Pillow-tilt up                               |
| `MotorTiltDown`   | `0x00000020`         | Pillow-tilt down                             |
| `MotorLumbarUp`   | `0x00000040`         | Lumbar up                                    |
| `MotorLumbarDown` | `0x00000080`         | Lumbar down                                  |
| `MassageStep`     | `0x00000100`         | Cycle global massage pattern                |
| `MassageTimerStep`| `0x00000200`         | Cycle massage auto-off timer                |
| `MassageHeadUp`   | `0x00000800`         | Head massage intensity +1 (wraps 3 -> 0)    |
| `MassageHeadDown` | `0x00800000`         | Head massage intensity -1                   |
| `MassageFootUp`   | `0x00000400`         | Foot massage intensity +1                   |
| `MassageFootDown` | `0x01000000`         | Foot massage intensity -1                   |
| `MassageWaveStep` | `0x10000000`         | Cycle wave pattern                           |
| `ToggleLights`    | `0x00020000`         | Under-bed light toggle (no RGB control)     |

## Motion semantics

The physical remote *streams* motion packets ~40 ms apart while the
button is held. The control box stops the motor when packets stop
arriving for ~60 ms, **or** when a packet with a non-motion bit (preset,
massage-step, lights) arrives.

We emulate "hold for 1 second" with 25 packets × 40 ms + a trailing
idle packet (`0x04 0x02 0x00 0x00 0x00 0x00`) as an explicit STOP.

If you see motion overshoot by >150 ms on your unit, bump the 40 ms
delay in `prodigy_okin.yaml` down to 30 ms. LP firmware revisions vary
slightly.

## Massage cycling semantics

Unlike Gen2 (which has `MVI 0:N` for absolute level), Okin only
supports stepping. `MassageHeadUp` once = Off -> Low; again = Low -> Med;
again = Med -> High; again = High -> Off. We keep an on-device counter
(`massage_head_level_current`) with `restore_value: true` so HA sees
consistent levels across reboots.

If someone uses the physical remote to step the massage while ESPHome
is also connected, the counter will drift. There's no feedback path to
correct this on Okin. Workaround: press "Bed Massage Head = Off" in HA
to force-resync to a known state.

## Undocumented bits (pending verification)

Left as comments in `smartbed-mqtt` `Common/Commands.ts`:

| Suspected name    | Bit          | Notes                                         |
|-------------------|--------------|-----------------------------------------------|
| `Reset`           | `0x08001000` | Maybe factory reset; NOT tested, don't send.  |
| `MassageWaveStep2`| `0x00100000` | Possibly a second wave channel.               |
| `MassageMode2`    | `0x00200000` | Possibly a second mode toggle.                |
| `MassageLumbarUp` | `0x00400000` | Possibly lumbar massage on 4-zone models.     |

If you discover what these do on your unit, PR updates here and in the
matching `prodigy_okin.yaml` comment block.

## How to capture more

1. Put the physical LP remote into advertising mode and use nRF
   Connect (Android) to sniff its writes to the control box. Filter
   by the service UUID above.
2. Alternatively, run a Raspberry Pi with `btmon` and let the LP app
   drive the bed. Dump:
   ```
   sudo btmon -i hci0 -w /tmp/lp.snoop
   ```
   Wireshark can decode the GATT write payloads.
3. For on-device capture, flash the M5Stack Atom Lite with the Jura
   proxy firmware (`esphome-bt-proxy-atom-lite`) — it's a passive
   Bluetooth proxy, so you can watch traffic in Home Assistant's
   bluetooth integration without interfering with bonding.
