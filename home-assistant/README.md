# Home Assistant assets

This directory contains optional Home Assistant configuration to make
the bed easy to use from a phone or tablet on the nightstand.

## What's in here

| File | Purpose |
|---|---|
| `dashboards/bed-control.yaml` | Stock-Lovelace dashboard with status, presets, motion pad with **press-and-hold**, motion-duration slider, massage controls, and lights toggle. |
| `packages/bed-helpers.yaml` | A single HA script (`script.bed_motion_long_press`) that the dashboard's hold actions call to drive the bed motor longer than a normal tap. |

## Install

1. Drop `packages/bed-helpers.yaml` somewhere HA reads
   (e.g. `/config/packages/bed-helpers.yaml`) and ensure
   `configuration.yaml` contains:

   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```

   Restart Home Assistant.

2. **Settings → Dashboards → Add → New from scratch → Open in raw
   configuration editor**, paste the contents of
   `dashboards/bed-control.yaml`, save.

3. If your `device_name:` in the ESPHome YAML is **not**
   `espbedleft`, do a find-and-replace on the dashboard YAML to swap
   `espbedleft` for your actual device name.

That's it. The dashboard works against the stock built-in HA cards;
no HACS required.

## Multiple beds

The dashboard supports one bed per copy. For two beds (left + right),
duplicate the dashboard YAML, change every entity prefix from
`espbedleft` to `espbedright`, and add it as a second dashboard or as
a second view inside one dashboard.
