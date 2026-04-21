#!/usr/bin/env python3
"""
discover_bed.py
===============

Scan for Leggett & Platt Prodigy BLE control boxes on the host's BLE
adapter and print the MAC address, advertised services, and (most
importantly) the *variant* you should configure in espbedleft.yaml.

Requirements:
    pip install "bleak>=0.22"

Usage:
    python scripts/discover_bed.py          # scan 30 s, print table
    python scripts/discover_bed.py --json   # machine-readable output
    python scripts/discover_bed.py --timeout 60 --name-contains "LP"

Variant detection:
    Okin : advertises service 62741523-52f9-8864-b1ab-3b3a8d65950b
    Gen2 : advertises service 45e25100-3171-4cfc-ae89-1d83cf8d8071

Both variants advertise with local names like "LP Remote", "Prodigy",
"LP-BLE", or occasionally a generic "RM-xxxx". Use --name-contains to
narrow the scan if you're in a noisy environment.

This script is intentionally stand-alone so you can run it on a laptop
with a USB BLE dongle BEFORE you have ESPHome flashed. Once the device
is up you can use `scripts/sniff_ble.sh` to capture traffic via the
ESPHome BLE scanner running on the flashed C6.
"""

from __future__ import annotations

import argparse
import asyncio
import json
import sys
from dataclasses import dataclass, asdict
from typing import Optional

try:
    from bleak import BleakScanner
    from bleak.backends.device import BLEDevice
    from bleak.backends.scanner import AdvertisementData
except ImportError:
    sys.stderr.write(
        "bleak not installed. Run:   pip install 'bleak>=0.22'\n"
    )
    sys.exit(2)


# Service UUIDs lifted from richardhopton/smartbed-mqtt (MIT), see
# docs/ble-protocol/ for derivation.
OKIN_SERVICE = "62741523-52f9-8864-b1ab-3b3a8d65950b"
GEN2_SERVICE = "45e25100-3171-4cfc-ae89-1d83cf8d8071"


@dataclass
class Found:
    address: str
    name: Optional[str]
    rssi: int
    services: list[str]
    variant: str  # "okin" | "gen2" | "unknown"


def classify(services: list[str]) -> str:
    services_lower = [s.lower() for s in services]
    if OKIN_SERVICE in services_lower:
        return "okin"
    if GEN2_SERVICE in services_lower:
        return "gen2"
    return "unknown"


async def scan(
    timeout: float, name_contains: Optional[str]
) -> list[Found]:
    results: dict[str, Found] = {}

    def detection_cb(device: BLEDevice, adv: AdvertisementData) -> None:
        name = adv.local_name or device.name
        if name_contains and (
            name is None or name_contains.lower() not in name.lower()
        ):
            return
        # Only keep entries that look like bed controllers (either
        # advertise one of our service UUIDs, or at least have a hint
        # in the local name).
        svc_list = [s for s in (adv.service_uuids or [])]
        variant = classify(svc_list)
        if variant == "unknown":
            hint = (name or "").lower()
            if not any(tok in hint for tok in (
                "lp", "prodigy", "leggett", "okin", "richmat", "bed"
            )):
                return
        results[device.address] = Found(
            address=device.address,
            name=name,
            rssi=adv.rssi,
            services=svc_list,
            variant=variant,
        )

    async with BleakScanner(detection_cb):
        await asyncio.sleep(timeout)
    return list(results.values())


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[1])
    p.add_argument("--timeout", type=float, default=30.0)
    p.add_argument("--name-contains", default=None)
    p.add_argument("--json", action="store_true", dest="as_json")
    args = p.parse_args()

    found = asyncio.run(scan(args.timeout, args.name_contains))

    if args.as_json:
        print(json.dumps([asdict(f) for f in found], indent=2))
        return 0

    if not found:
        print("No candidates. Try --timeout 60 or --name-contains with"
              " a partial name seen in nRF Connect.")
        return 1

    print(f"{'ADDRESS':<20} {'RSSI':>5}  {'VARIANT':<8}  NAME")
    print("-" * 70)
    for f in sorted(found, key=lambda x: x.rssi, reverse=True):
        print(f"{f.address:<20} {f.rssi:>5}  {f.variant:<8}  "
              f"{f.name or '(no name)'}")
    print()
    print("Next steps:")
    print(
        "  1. Set `bed_mac` in espbedleft.yaml to the MAC above"
        " (lowercase, colons).\n"
        "  2. If variant is 'gen2', switch the package include in"
        " espbedleft.yaml to prodigy_gen2.yaml.\n"
        "  3. Re-run `esphome config espbedleft.yaml` to validate."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
