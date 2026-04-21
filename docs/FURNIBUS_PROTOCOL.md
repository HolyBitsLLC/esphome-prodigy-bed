# FurniBus Bluetooth Classic Protocol — Leggett & Platt Prodigy 2.0

Reverse-engineered from `com.leggett.prodigy2` APK v2.2.0 (decompiled with jadx).

## Transport Layer

| Parameter | Value |
|-----------|-------|
| **Profile** | Bluetooth Classic SPP (Serial Port Profile) |
| **UUID** | `00001101-0000-1000-8000-00805F9B34FB` |
| **Socket** | RFCOMM via `createRfcommSocketToServiceRecord()` |
| **Pairing** | Bond required. Default passcode: `4321`. Unplug bed for 60s to enter pairing mode. |
| **Connection limit** | Bed accepts only **one** Bluetooth connection at a time. |
| **Bluegiga module** | OUI `88:6B:0F` (Bluegiga Technologies OY) |

## Packet Format (Protocol Revision 0)

8-byte frames sent over the SPP serial stream:

```
Byte 0: 0xE5        (addr=0xE0 + size=4 + 1 = 0xE5)
Byte 1: 0xFE        (command)
Byte 2: 0x16        (subcommand = 22)
Byte 3: keycode[31:24]   (MSB)
Byte 4: keycode[23:16]
Byte 5: keycode[15:8]
Byte 6: keycode[7:0]     (LSB)
Byte 7: checksum         (~(sum of bytes 0..6) & 0xFF)
```

### Checksum

```
checksum = bitwise_NOT(byte0 + byte1 + byte2 + byte3 + byte4 + byte5 + byte6) & 0xFF
```

### Timer Packet

```
Byte 0: 0xE5
Byte 1: 0xFE
Byte 2: 0x16
Byte 3: 0xFF
Byte 4: action (0=MEM1, 1=MEM2, 2=MEM3, 3=MEM4, 16=ALL_FLAT, 32=DEACTIVATE)
Byte 5: delay_minutes[15:8]  (MSB)
Byte 6: delay_minutes[7:0]   (LSB)
Byte 7: checksum
```

### Alarm Timer Packet

Same as regular packet with keycode = `0xFD000000 + delay_minutes`.

## Sending Behavior

- **Active command**: Send packet every **100ms** while button is held (continuous sending)
- **After release**: Continue sending `keycode=0` packets for ~10 seconds (100 × 100ms)
- **Idle keepalive**: Send `keycode=0` packet every ~2 seconds (every 20th cycle of 100ms)
- **Button hold**: `addKey(code)` on press, `removeKey(code)` on release (bitwise OR/AND NOT)
- **Multiple buttons**: Keycodes are OR'd together for simultaneous operation

## Feedback (Bed → Controller)

The bed sends status packets back. Format:

```
Byte 0: (addr & 0x0F) → payload size
Bytes 1..N+1: payload (N = size from byte 0)
  [0]: command
  [1]: subcommand
  [2..5]: LED code (up to 4 bytes, big-endian)
  [6]: status byte (if size > 5)
Byte N+2: checksum (~(sum of byte0..byteN+1))
```

## Keycodes — Motor Control

| Keycode | Hex | Function | UI Element |
|---------|-----|----------|------------|
| 1 | `0x00000001` | **Head Up** (M1 OUT) | head_slider up / head1 button |
| 2 | `0x00000002` | **Head Down** (M1 IN) | head_slider down / head2 button |
| 4 | `0x00000004` | **Foot Up** (M2 OUT) | foot_slider up / foot1 button |
| 8 | `0x00000008` | **Foot Down** (M2 IN) | foot_slider down / foot2 button |
| 16 | `0x00000010` | **Pillow Tilt Up** (M3 OUT) | pillow_slider up / pillow1 button |
| 32 | `0x00000020` | **Pillow Tilt Down** (M3 IN) | pillow_slider down / pillow2 button |
| 64 | `0x00000040` | Motor 4 Out (M4 OUT) | — |
| 128 | `0x00000080` | Motor 4 In (M4 IN) | — |
| 256 | `0x00000100` | Motor 5 Out / **Massage Power** | onoff button |
| 512 | `0x00000200` | Motor 5 In (M5 IN) | — |

## Keycodes — Massage

| Keycode | Hex | Function | UI Element |
|---------|-----|----------|------------|
| 256 | `0x00000100` | **Massage Power On/Off** | onoff button |
| 1024 | `0x00000400` | **Massage Program Down** | massage foot1 |
| 2048 | `0x00000800` | **Massage Program Up** | massage head1 |
| 524288 | `0x00080000` | **Massage Intensity Down** | — |
| 1048576 | `0x00100000` | **Massage Intensity Up** | — |
| 2097152 | `0x00200000` | **Massage Pulse Length Down** | — |
| 4194304 | `0x00400000` | **Massage Pulse Length Up** | — |

## Keycodes — Presets & Memory

| Keycode | Hex | Function | UI Element |
|---------|-----|----------|------------|
| 4096 | `0x00001000` | **Memory Position 1** (recall) | m1 button |
| 8192 | `0x00002000` | **Memory Position 2** (recall) | m2 button |
| 16384 | `0x00004000` | **Memory Position 3** / Snore | snore button |
| 32768 | `0x00008000` | **Memory Position 4** | — |
| 65536 | `0x00010000` | **Memory Store** | set button |
| 134217728 | `0x08000000` | **Flat** / Stop Massage+Light+Heater | flat button |

## Keycodes — Light & Heater

| Keycode | Hex | Function | UI Element |
|---------|-----|----------|------------|
| 131072 | `0x00020000` | **Toggle Floor Light** | light button |
| 8388608 | `0x00800000` | **Light Intensity Down** | — |
| 16777216 | `0x01000000` | **Light Intensity Up** | — |
| 33554432 | `0x02000000` | **Heater Temp Down** | — |
| 67108864 | `0x04000000` | **Heater Temp Up** | — |

## Keycodes — MLH (Massage/Light/Heater) Presets

| Keycode | Hex | Function |
|---------|-----|----------|
| 268435456 | `0x10000000` | **Store MLH Settings** |
| 536870912 | `0x20000000` | **MLH Memory 1** |
| 1073741824 | `0x40000000` | **MLH Memory 2** |
| -2147483648 | `0x80000000` | **MLH Memory 3** |

## Keycodes — Special

| Keycode | Hex | Function |
|---------|-----|----------|
| 0 | `0x00000000` | **Done / No Action** (keepalive) |
| 262144 | `0x00040000` | **Dummy** (no-op) |
| -50331648 | `0xFD000000` | **Alarm Command** (+ minutes offset) |
| -48234496 | `0xFD1F0000` | **Alarm Cancel** |
| -14680064 | `0xFF200000` | **Timer Cancel** |

## Timer Actions

| Value | Function |
|-------|----------|
| 0 | Go to Memory Position 1 |
| 1 | Go to Memory Position 2 |
| 2 | Go to Memory Position 3 |
| 3 | Go to Memory Position 4 |
| 16 | Go Flat |
| 32 | Deactivate timer |

## Notes

- **Dual-value keycodes**: `MASSAGE_POWER` (256) shares value with `M5_OUT`. `SNORE` (16384) shares with `MEMORY_POSITION_3`. `FLAT` (0x08000000) shares with `STOP_MASSAGE_LIGHT_HEATER`. These are context-dependent aliases on the same keycode.
- **Protocol revision 1** (BLE variant): Uses 6-byte packets `[0x04, 0x02, key[3], key[2], key[1], key[0]]` without checksum. Same keycodes.
- **ESP32-C6 incompatible**: The bed's Bluegiga module uses Bluetooth Classic (BR/EDR) only. ESP32-C6/C3/S2/S3 lack Classic BT radio. Only the original ESP32 supports Classic BT + WiFi.
