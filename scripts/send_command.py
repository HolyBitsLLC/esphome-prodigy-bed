#!/usr/bin/env python3
"""
send_command.py
===============

Send an ad-hoc command directly to the bed over BLE, without going
through ESPHome or Home Assistant. Useful for:
  * Reverse-engineering additional commands not yet in the YAML
  * Bench-testing a freshly discovered bed to confirm the protocol
  * Writing a quick recovery script if OTA is wedged

Usage:
    # Okin: 6 raw bytes as hex pairs
    python scripts/send_command.py <MAC> okin 04020800 0000

    # Gen2: ASCII string in quotes
    python scripts/send_command.py <MAC> gen2 "MEM 0"
    python scripts/send_command.py <MAC> gen2 "M 0::"        # head up
    python scripts/send_command.py <MAC> gen2 "STOP"

Requires: pip install 'bleak>=0.22'

NOTE: bed control boxes only allow ONE BLE central at a time. If your
ESPHome device is currently connected this script will queue forever.
Power-cycle the C6 or disable its ble_client to hand control over.
"""

from __future__ import annotations

import argparse
import asyncio
import sys

from bleak import BleakClient

OKIN_SERVICE = "62741523-52f9-8864-b1ab-3b3a8d65950b"
OKIN_WRITE   = "62741525-52f9-8864-b1ab-3b3a8d65950b"
GEN2_SERVICE = "45e25100-3171-4cfc-ae89-1d83cf8d8071"
GEN2_WRITE   = "45e25101-3171-4cfc-ae89-1d83cf8d8071"


async def main() -> int:
    p = argparse.ArgumentParser()
    p.add_argument("mac")
    p.add_argument("variant", choices=["okin", "gen2"])
    p.add_argument("payload", nargs="+",
                   help="hex bytes (okin) or literal ASCII (gen2)")
    args = p.parse_args()

    if args.variant == "okin":
        hex_str = "".join(args.payload).replace(" ", "").replace(":", "")
        if len(hex_str) % 2:
            print("odd-length hex", file=sys.stderr)
            return 2
        data = bytes.fromhex(hex_str)
        char = OKIN_WRITE
    else:
        data = " ".join(args.payload).encode("ascii")
        char = GEN2_WRITE

    print(f"[+] Connecting to {args.mac} …")
    async with BleakClient(args.mac, timeout=30.0) as client:
        print(f"[+] Writing {data!r} to {char}")
        await client.write_gatt_char(char, data, response=False)
        print("[+] Sent.")
    return 0


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
