#!/bin/sh
# Copies the pre-baked PlatformIO core (toolchains, frameworks) into the
# persistent /pio volume on first run. Base image: /pio-baked does not exist
# and this is a no-op.
set -e

if [ -d /pio-baked ] && [ ! -f /pio/.baked-synced ]; then
    echo "[entrypoint] seeding /pio from pre-baked image layer..."
    mkdir -p /pio
    cp -a /pio-baked/. /pio/
    touch /pio/.baked-synced
fi

exec "$@"
