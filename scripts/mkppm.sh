#!/bin/sh
# Convert a photo into the 8-bit binary PPM that CONFIG_DRM_PANIC_IMAGE takes.
#
# usage: mkppm.sh <photo> <out.ppm> [max-size]
#
# The kernel scales the image to fit the QR code screen's viewport, so there
# is no point in a source bigger than the largest viewport you will see:
# three quarters of the screen's shorter side, 810 pixels at 1080p. The
# default limit, 1080x1080, also covers 1440 pixel wide phones. Every pixel
# costs 3 bytes in the kernel.
set -eu

[ $# -ge 2 ] || { echo "usage: $0 <photo> <out.ppm> [max-size]" >&2; exit 1; }
size=${3:-1080x1080}

if command -v magick >/dev/null 2>&1; then
	im=magick
else
	im=convert
fi

"$im" "$1" -auto-orient -strip -resize "${size}>" -depth 8 "ppm:$2"
head -c 32 "$2" | head -n 2 | tr '\n' ' '
echo "-> $2 ($(wc -c < "$2") bytes)"
