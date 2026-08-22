# Docker Environment — ESP32-Bit-Pirate

Complete, isolated PlatformIO build/test environment. Dedicated branch:
nothing here affects the firmware sources or the project CI.

## What's inside

- `python:3.12-slim` + build-essential (gcc for the native tests) + git + usbutils
- PlatformIO Core (upgraded during image build)
- `full` target (default): **pioarduino 55.03.37** platform + **ESP32-S3 (xtensa)** and **ESP32-C6 (riscv)** toolchains + Arduino frameworks pre-baked into the image (~4 GB)
- The entrypoint seeds the `/pio` cache into the `pio_home` volume on first run; subsequent builds download nothing

## Usage (from the repository root)

PowerShell / bash:

```bash
cd docker
docker compose build            # first time only (takes a while)

# Native unit tests (same gate as the project CI)
docker compose run --rm pio pio test -e native-tests

# Build firmware for a specific board
docker compose run --rm pio pio run -e s3-devkit
docker compose run --rm pio pio run -e cardputer

# Interactive shell inside the environment
docker compose run --rm pio bash
```

## Flashing the device

The container is meant for **build/test**. To flash:

- **Windows/macOS**: run `pio run -e <env> -t upload` on the host (PlatformIO installed) pointing to your COM/USB port.
- **Linux**: uncomment the `devices:` block in `docker-compose.yml`, adjust the path (`/dev/ttyACM0`, `/dev/ttyUSB0`) and flash from inside the container. Add your user to the `dialout` group if needed.

## Cache

| Volume      | Content                                       |
|-------------|-----------------------------------------------|
| `pio_home`  | toolchains, frameworks, download cache         |
| `pio_build` | incremental build objects (`.pio/`)            |

To wipe everything: `docker compose down -v`.

## Notes

- The `full` image is ~4 GB; if you prefer the slim one (packages download on
  first use), change `target: full` to `target: base` in `docker-compose.yml`.
- Do not put tokens or secrets in the image or in compose files. Wi-Fi
  credentials belong in your local `platformio.ini`/secrets only, never committed.
