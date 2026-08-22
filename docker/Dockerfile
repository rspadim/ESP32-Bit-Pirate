# ESP32-Bit-Pirate - PlatformIO build & test environment
#
# Targets:
#   base : slim image; PlatformIO packages download on first use (cached in the
#          pio_home volume afterwards)
#   full : same as base, but PRE-BAKES the exact pioarduino platform used by
#          this project plus the ESP32-S3 and ESP32-C6 toolchains and Arduino
#          frameworks, so the first build works offline-fast (~4 GB image).
#
# Build:  docker compose build
# Use  :  see README.md

FROM python:3.12-slim AS base

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        git \
        usbutils \
    && rm -rf /var/lib/apt/lists/* \
    && pip install --no-cache-dir -U platformio

ENV PLATFORMIO_CORE_DIR=/pio \
    PLATFORMIO_SETTING_ENABLE_PROJECTS_CACHE=true

COPY entrypoint.sh /usr/local/bin/entrypoint.sh
RUN chmod +x /usr/local/bin/entrypoint.sh

WORKDIR /work
ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
CMD ["pio", "--version"]


FROM base AS full

# Pre-bake platform + toolchains into /pio-baked; entrypoint copies it into
# the persistent /pio volume on first run.
COPY warmup/ /tmp/warmup/
RUN set -eux; \
    PLATFORMIO_CORE_DIR=/pio-baked pio run -d /tmp/warmup -e s3-warmup; \
    PLATFORMIO_CORE_DIR=/pio-baked pio run -d /tmp/warmup -e c6-warmup; \
    rm -rf /tmp/warmup
