#!/bin/sh
# Regenerates the bin illustrations from scripts/bin_artwork.mjs. Needs Node.js.
set -eu
cd "$(dirname "$0")/.."
root=$PWD
tools=$(mktemp -d)
trap 'rm -rf "$tools"' EXIT
npm install --silent --no-save --prefix "$tools" @resvg/resvg-js@2.6.2
cd "$tools"
node "$root/scripts/generate_images.mjs" \
    "$root/lib/core/src/images/bin_images.c" "$root/lib/core/src/images/bin_images.h"
