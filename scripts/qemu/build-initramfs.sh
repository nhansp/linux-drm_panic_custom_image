#!/bin/sh
# Build the initramfs whose /init acts as a compositor.
#
# usage: build-initramfs.sh <kernel-src> <out-dir>
#
# /init exports the KUnit driver emulation screens to /dev/vda, takes the
# screen as DRM master with its own dumb buffer, draws a desktop on it, and
# triggers sysrq-c five seconds later. The kernel tree only provides the
# UAPI headers.
set -eu

[ $# -eq 2 ] || { echo "usage: $0 <kernel-src> <out-dir>" >&2; exit 1; }
here=$(dirname "$(realpath "$0")")
src=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")

make -C "$src" ARCH=arm64 O="$out/uapi-build" INSTALL_HDR_PATH="$out/uapi" headers_install >/dev/null
"${CC:-aarch64-linux-gnu-gcc}" -static -O2 -Wall -Wno-unused-result -I "$out/uapi/include" \
	"$here/init.c" -o "$out/init"
python3 "$here/mkcpio.py" "$out/initramfs.cpio" "$out/init"
echo "initramfs: $out/initramfs.cpio"
