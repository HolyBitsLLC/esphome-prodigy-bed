#!/usr/bin/env python3
"""
probe_characteristics.py
========================

Given a known bed MAC, connect and enumerate services + characteristics.
Use this to *verify* that your control box matches the smartbed-mqtt
protocol snapshot before flashing ESPHome — if the UUIDs don't match
what's in the YAML packages, do NOT flash yet (we'll be writing to the
wrong handle).

Usage:
    python scripts/probe_characteristics.py <MAC>
    python scripts/probe_characteristics.py <MAC> --write-test

With --write-test we send a single STOP packet to the variant-appropriate
characteristic. This is a no-op on a bed that's already idle and is the
safest smoke test.

Requires: pip install 'bleak>=0.22'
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
GEN2_NOTIFY  = "45e25103-3171-4cfc-ae89-1d83cf8d8071"

# STOP packets as they appear on each variant. Sending a no-op STOP is
# the safest verification bite because a bed that's idle will simply
# receive and ignore it.
OKIN_STOP = bytes([0x04, 0x02, 0x00, 0x00, 0x00, 0x00])
GEN2_STOP = b"STOP"


async def main() -> int:
    p = argparse.ArgumentParser()
    p.add_argument("mac")
    p.add_argument("--write-test", action="store_true")
    args = p.parse_args()

    print(f"[+] Connecting to {args.mac} …")
    async with BleakClient(args.mac, timeout=30.0) as client:
        print(f"[+] Connected. Services:")
        variant = None
        for service in client.services:
            marker = ""
            su = service.uuid.lower()
            if su == OKIN_SERVICE:
                marker = "  << OKIN"
                variant = "okin"
            elif su == GEN2_SERVICE:
                marker = "  << GEN2"
                variant = "gen2"
            print(f"    {service.uuid}{marker}")
            for char in service.characteristics:
                props = ",".join(char.properties)
                print(f"        {char.uuid}  [{props}]")

        if variant is None:
            print("[-] Neither Okin nor Gen2 service found. This is NOT a"
                  " Prodigy 2.0 BLE controller (or firmware has drifted).")
            return 1

        if args.write_test:
            if variant == "okin":
                payload = OKIN_STOP
                char = OKIN_WRITE
            else:
                payload = GEN2_STOP
                char = GEN2_WRITE
            print(f"[+] Writing {payload!r} to {char} …")
            await client.write_gatt_char(char, payload, response=False)
            print(f"[+] Write OK. The bed should not move (this is a"
                  f" STOP packet).")

        if variant == "gen2":
            print(f"[+] Subscribing to notify on {GEN2_NOTIFY} for 5 s …")
            def cb(_, data):
                print(f"    notify: {data.hex()}  ({list(data)})")
            await client.start_notify(GEN2_NOTIFY, cb)
            await asyncio.sleep(5)
            await client.stop_notify(GEN2_NOTIFY)

    print("[+] Done.")
    return 0


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
