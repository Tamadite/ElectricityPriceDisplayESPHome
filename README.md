# Electricity Price Display on ESPHome

ESPHome firmware for an ESP32 and ILI9341 display. It shows household power use, the current electricity price, daily energy use, and a rolling 24-hour electricity-price chart.

The chart uses timestamped price intervals from the HACS [Nord Pool integration](https://github.com/custom-components/nordpool) in Home Assistant. It starts at the current local hour, clips the elapsed portion of that hour, shades the next calendar day, and leaves periods without prices blank. Hourly grid divisions remain in place; labels show every single-digit hour and alternate two-digit hours to improve readability.

<img width="320" height="419" alt="picsample" src="https://github.com/user-attachments/assets/f18e8b65-96f9-4380-bd8f-e05a4b1e2275" />

## Requirements

- Home Assistant with the HACS `custom-components/nordpool` integration configured for your bidding area.
- A Nord Pool sensor exposing `raw_today` and `raw_tomorrow` attributes with `start`, `end`, and `value` fields.
- ESPHome and an ESP32 board compatible with the configuration in `power-display-esphome.yaml`.
- An ILI9341 display wired to the pins specified in that YAML file, or update those pins for your hardware.
- The two icon image files referenced by the ESPHome configuration.
- More detailed information on hardware, wiring, casing, etc. can be found in original project https://github.com/johannyren/PowerDisplayESPHome

This project uses the HACS custom integration, not Home Assistant's built-in Nord Pool integration. Entity IDs are specific to each Home Assistant installation; replace the examples in both YAML files with your own entity IDs.

## Setup

### 1. Install the Nord Pool integration

Install the HACS [Nord Pool integration](https://github.com/custom-components/nordpool), restart Home Assistant if requested, and configure the correct bidding area and currency. Confirm the sensor has `raw_today` and `raw_tomorrow` attributes. Tomorrow's prices are normally published in the afternoon; before publication, a chart with today's data only will correctly have no tomorrow prices to draw.

### 2. Add the Home Assistant chart-price template

Find your Nord Pool entity ID in **Developer Tools > States**. It will look like `sensor.some_nordpool_entity`; use your actual entity ID, not this example. In `power-display-homeassistant.yaml`, replace the example entity ID `sensor.nordpool_kwh_se4_sek_3_10_025` with yours everywhere it appears.

Add the template sensor under the existing `template:` section in Home Assistant, or install it as a package if packages are enabled. If your configuration already has a `template:` key, merge the list item into it; do not create a duplicate top-level `template:` key.

Reload template entities or restart Home Assistant. The resulting entity is `sensor.power_display_chart_prices`. Its `intervals` attribute contains a `json:` prefix followed by an array of `[start_epoch, end_epoch, price]` entries. Epoch values are Unix timestamps in seconds.

### 3. Configure ESPHome secrets

Create or update the ESPHome `secrets.yaml` file with your own values:

```yaml
encryption_key: "REPLACE_WITH_A_RANDOM_BASE64_KEY"
wifi_ssid: "YOUR_WIFI_NAME"
wifi_password: "YOUR_WIFI_PASSWORD"
fallback_password: "A_DIFFERENT_STRONG_PASSWORD"
ota_password: "A_STRONG_OTA_PASSWORD"
```

Generate a 32-byte random key and Base64-encode it for `encryption_key` (for example, `openssl rand -base64 32`). Keep `secrets.yaml` private and out of GitHub.

Never publish real Wi-Fi credentials, API encryption keys, OTA passwords, or a populated `secrets.yaml`.

### 4. Set your Home Assistant entities

In `power-display-esphome.yaml`, replace the example Home Assistant entity IDs with IDs from your installation:

- `import_el` and `export_el`: power sensors. If you have no export sensor, use the commented import-only line in the display lambda and remove or adjust the export sensor reference.
- `nordpool_max`, `price_now`, `nordpool_today`, and `nordpool_tomorrow`: your HACS Nord Pool entity and its attributes. The entity ID is installation-specific; use the same one you entered in `power-display-homeassistant.yaml`.
- `consumption_today`: your daily energy helper entity. See the next section.
- `nordpool_chart_intervals`: normally keep this pointed at `sensor.power_display_chart_prices`, or change it to the template sensor name you chose.

The chart's timestamped feed is separate from the current-price and other values shown outside the chart.

### 5. Create a daily energy helper

The `id: consumption_today` in ESPHome is an internal code ID. Its `entity_id` must point to a Home Assistant sensor that reports energy consumed since the start of the current day, in **kWh**. The example `sensor.forbrukning_huset_per_dag` is not a standard entity and will differ between installations.

If you already have a cumulative energy sensor in kWh that steadily increases, create a daily Utility Meter helper:

1. In Home Assistant, open **Settings > Devices & services > Helpers** and choose **Create helper**.
2. Select **Utility Meter**.
3. Give it a name, such as `Daily household energy`.
4. Choose your cumulative energy sensor as the input/source and select a **daily** meter cycle.
5. Create the helper and note its entity ID, for example `sensor.daily_household_energy`.
6. In `power-display-esphome.yaml`, replace the example entity ID under `id: consumption_today` with the helper's entity ID:

```yaml
	- platform: homeassistant
		id: consumption_today
		entity_id: sensor.daily_household_energy
```

Use the actual entity ID Home Assistant assigns. If your source reports Wh rather than kWh, convert it to kWh or adjust the display formatting before using it, because the display labels this value in kWh.

If you only have a live power sensor (W or kW), first create an Integral helper to convert power over time into cumulative energy, then use that energy sensor as the Utility Meter source. Check the resulting unit and value in Home Assistant before connecting it to the display.

### 6. Add the runtime files and image assets

Keep these files together in the ESPHome configuration directory:

- `power-display-esphome.yaml`
- `power_display.h`
- `rolling_price_window.h`
- `solar_energy32.png`
- `electrical_tower32.png`

The YAML includes both headers and references both PNG files by filename. The PNG files are required unless you replace the image definitions with your own assets or remove the icons and their calls.

### 7. Compile and install

Compile from the ESPHome configuration directory:

```sh
esphome compile power-display-esphome.yaml
```

Install using the ESPHome dashboard or your usual ESPHome deployment method. The provided configuration targets `esp32dev` and an ILI9341 display; verify the board, wiring, rotation, and display pins against your hardware before flashing.

## Verify the price feed

In Home Assistant, open **Developer Tools > Template** and run:

```jinja
{% set entity = 'sensor.YOUR_NORDPOOL_ENTITY' %}
{% set feed = state_attr('sensor.power_display_chart_prices', 'intervals') or '' %}
{% set prices = feed[5:] | from_json if feed.startswith('json:') else [] %}
Now: {{ now() }}
Today intervals: {{ (state_attr(entity, 'raw_today') or []) | length }}
Tomorrow intervals: {{ (state_attr(entity, 'raw_tomorrow') or []) | length }}
Feed intervals: {{ prices | length }}
Feed ends: {{ prices[-1][1] | timestamp_custom('%Y-%m-%d %H:%M', true) if prices else 'empty' }}
```

Replace `sensor.YOUR_NORDPOOL_ENTITY` with your actual Nord Pool entity ID before running the template. The feed interval count should equal today's plus tomorrow's interval count. The ESPHome log also reports the received attribute length under the `chart_prices` tag. The chart refreshes every 10 seconds.

At midnight, tomorrow's prices become today's prices and the next-day shading should clear. It should return at the next midnight boundary in the visible 24-hour window. The wall-clock chart keeps 24 hourly slots on daylight-saving transitions; a skipped local hour has no price interval, and repeated local time is compressed into its hour slot.

## Troubleshooting

- **No tomorrow prices:** Check `raw_tomorrow` in Home Assistant. Nord Pool normally publishes the next day's prices in the afternoon. Until then, only available intervals are drawn.
- **ESPHome feed is empty or shorter than expected:** Check the Home Assistant template entity and its `intervals` attribute. Ensure the Nord Pool entity ID is correct and that the template is reloaded after changes.
- **Prices arrive but chart is blank:** Check the ESPHome `chart_prices` received-byte log, verify the Home Assistant clock is valid, and confirm the clock timezone matches the timestamps' local market day.
- **Build fails on missing image files:** Add the two PNG files listed above or update/remove their YAML image definitions.
- **Compiler warning about `freertos/task_snapshot.h`:** This warning comes from the ESP-IDF/ESP Diagnostics dependency, not from the chart code. It is non-fatal if the build completes successfully; update ESPHome/dependencies when a compatible release is available.

## Files to publish

### Required to use the project

- `README.md`
- `power-display-esphome.yaml`
- `power_display.h`
- `rolling_price_window.h`
- `power-display-homeassistant.yaml`
- `solar_energy32.png` and `electrical_tower32.png` (or your replacement icon assets)

The image files are referenced by the ESPHome YAML but are not present in this workspace. Add them before publishing a ready-to-build repository, or update the YAML to use assets that you include.

### Final Note

Do not publish `secrets.yaml`, generated firmware/build directories, or the local example/notes files unless you have checked them for personal information and intentionally want them public.
