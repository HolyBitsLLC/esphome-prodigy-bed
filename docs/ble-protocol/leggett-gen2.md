# BLE protocol — Prodigy 2.0 PRO / "Gen2" (Richmat variant)

**Status**: implemented but not tested on this user's hardware. Enable
by swapping the `packages.prodigy:` include in `espbedleft.yaml` to
`prodigy_gen2.yaml`. The Gen2 path has been shipped by
`richardhopton/smartbed-mqtt` users; see that project's Discord for
per-model quirks.

## Identification

Gen2 control boxes advertise:

| Field                 | Value                                      |
|-----------------------|--------------------------------------------|
| Local name (typical)  | `Richmat-xxxx`, `LP Gen2`, `RM-xxxxxx`    |
| Primary service UUID  | `45e25100-3171-4cfc-ae89-1d83cf8d8071`     |

The `isSupported` check in `smartbed-mqtt` looks for exactly this
service UUID in `serviceUuidsList` of the advertising packet.

## GATT layout

```
service 45e25100-3171-4cfc-ae89-1d83cf8d8071
    |
    +-- characteristic 45e25101-3171-4cfc-ae89-1d83cf8d8071
    |     properties: Write Without Response
    |     purpose:    send commands (ASCII)
    |
    +-- characteristic 45e25103-3171-4cfc-ae89-1d83cf8d8071
          properties: Notify
          purpose:    state frames (11 bytes, see below)
```

**No pairing is required.** The Gen2 firmware exposes its GATT table
open. This makes recovery from reset-to-factory trivial compared to
Okin.

MTU: 247 is negotiated by the firmware. Payloads are short (≤24 bytes)
so the default ATT MTU of 23 also works.

## Command vocabulary (ASCII)

Reused from `richardhopton/smartbed-mqtt`, MIT license, files
`src/LeggettPlatt/Gen2/Commands.ts` and `setupMotorEntities.ts`:

### Presets

| Command         | Effect                                                |
|-----------------|-------------------------------------------------------|
| `MEM 0`         | Flat                                                  |
| `MEM 1`         | User slot 1 (common convention: Unwind / Zero-G)     |
| `MEM 2`         | User slot 2 (Sleep)                                  |
| `MEM 3`         | User slot 3 (Wake-up)                                |
| `MEM 4`         | User slot 4 (Relax)                                  |
| `SNR`           | Anti-snore (toggle)                                  |
| `SMEM N`        | Save current position to slot N (N = 1..4)           |
| `SNPOS 0`       | Save current position as anti-snore                  |
| `STOP`          | Halt all motors + massage                            |
| `GET STATE`     | Request an immediate notify frame with full state    |

### Motion

```
M <up>:<down>:<stop>
```

Each field is a concatenation of motor tokens (no delimiter between
tokens, `:` is the field separator):

| Token | Motor        |
|-------|--------------|
| `0`   | Head         |
| `1`   | Feet         |
| `2`   | Pillow (tilt)|
| `3`   | Lumbar       |

Examples (from the smartbed-mqtt implementation):

| String        | Meaning                               |
|---------------|---------------------------------------|
| `M 0::`       | Head up (start streaming)             |
| `M :0:`       | Head down                             |
| `M 01::`      | Head+feet up simultaneously           |
| `M 0:1:`      | Head up, feet down                    |
| `M ::01`      | Stop head+feet                        |
| `M :::`       | Stop everything (equivalent to STOP)  |

Motion is streamed the same way as Okin — the control box stops the
motor if packets stop arriving for ~60 ms. The `cmd_head_up` script
in `prodigy_gen2.yaml` sends `M 0::` 25× at 40 ms and then `STOP`.

### Massage

| Command         | Effect                                             |
|-----------------|----------------------------------------------------|
| `MVI 0:N`       | Head massage intensity; N ∈ {0,1,2,3}              |
| `MVI 1:N`       | Foot massage intensity; N ∈ {0,1,2,3}              |
| `MMODE 0:0`     | Massage wave ON                                    |
| `MMODE 0:2`     | Massage wave OFF                                   |
| `WSP 0:N`       | Massage wave level; N ∈ {1,2,3}                    |

### Under-bed lights (RGB-W)

| Command                    | Effect                                     |
|----------------------------|--------------------------------------------|
| `RGBENABLE 0:0`            | Lights off                                 |
| `RGBSET 0:RRGGBBWW`        | Lights on with 8-bit R/G/B/brightness      |

Note the hex payload is **not** prefixed with `0x` and is
upper-case only. Example: `RGBSET 0:FFD8A8FF` is a warm-white at full
brightness; `RGBSET 0:00000000` is effectively off (same as `RGBENABLE`).

## State notify frames

Frames from `45e25103-3171-4cfc-ae89-1d83cf8d8071` are 11 bytes long.
Byte-level semantics (decoded in
`smartbed-mqtt/src/LeggettPlatt/Gen2/setupEventListeners.ts`):

| Bytes     | Meaning                                              |
|-----------|------------------------------------------------------|
| `[0]`     | Wave state bitfield. `bit 1` set => wave OFF         |
|           | `byte[0] / 0x10` is the current wave level           |
| `[1]`     | (unknown — reserved?)                                |
| `[2]`     | Head massage. `0x40` => off; `0xC0+N` => level N    |
| `[3]`     | Foot massage. Same encoding as head                  |
| `[4..5]`  | (unknown — reserved?)                                |
| `[6]`     | Under-bed light status; `0x01` = on, `0x00` = off    |
| `[7]`     | Under-bed light R                                    |
| `[8]`     | Under-bed light G                                    |
| `[9]`     | Under-bed light B                                    |
| `[10]`    | Under-bed light brightness                           |

`GET STATE` triggers a frame immediately; otherwise frames are sent
every time an internal state bit changes.

We surface the head/foot massage levels as ESPHome `sensor` entities in
`prodigy_gen2.yaml`. The under-bed light RGBW state is not yet exposed
(TODO — HA doesn't have a clean template light for a read-only RGBW
feedback source).

## Gen2 vs Okin — which do I have?

| Signal                          | Okin            | Gen2          |
|---------------------------------|-----------------|---------------|
| Service UUID starts `62741523…` | ✔               |               |
| Service UUID starts `45e25100…` |                 | ✔             |
| Pairs on first connect          | ✔               |               |
| Exposes notify char             |                 | ✔             |
| ASCII commands                  |                 | ✔             |
| 6-byte binary commands          | ✔               |               |
| Under-bed light RGB             |                 | ✔             |

If both service UUIDs show up on your bench (some Gen2 boxes still
advertise the legacy Okin UUID for backward compatibility), prefer the
Gen2 code path — it's richer and gives you state feedback.
