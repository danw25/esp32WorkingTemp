# ESP32-C6 Temperature Sensor

Reads a MAX31855 thermocouple via SPI bit-bang on an ESP32-C6 DevKitC-1.
Displays temperature status on the onboard WS2812 RGB LED:
- 🔵 Blue — below 0 °C
- 🟢 Green — 0–50 °C
- 🔴 Red — above 50 °C

Also logs the ESP32-C6 internal temperature sensor alongside the thermocouple reading.

## Hardware

| Signal | GPIO |
|--------|------|
| DO     | 20   |
| CS     | 9    |
| CLK    | 21   |
| LED    | 8    |

Board: **ESP32-C6-DevKitC-1** (2 MB flash)

## Dev Environment Setup

1. **Install VS Code** — https://code.visualstudio.com
2. **Install the PlatformIO IDE extension** in VS Code
3. Clone this repo:
   ```
   git clone <repo-url>
   cd tempSensor
   ```
4. Open the folder in VS Code — PlatformIO will auto-detect the project.
5. PlatformIO will download the ESP-IDF toolchain and the `espressif/led_strip` component on first build automatically.

## Build & Flash

```bash
# Build
pio run

# Flash (update upload_port in platformio.ini to match your COM port)
pio run --target upload

# Monitor serial output
pio device monitor
```

> **Note:** `upload_port` and `monitor_port` in `platformio.ini` are set to `COM4`.
> Change these to match your machine's port (e.g. `/dev/ttyUSB0` on Linux/macOS).

## Dependencies

Managed via ESP-IDF Component Manager (`src/idf_component.yml`):
- [`espressif/led_strip`](https://components.espressif.com/components/espressif/led_strip) >= 2.0.0

These are downloaded automatically on first build; no manual install needed.
