#!/bin/sh
# Build an arm64 kernel for testing the patches in QEMU.
#
# usage: build-kernel.sh <kernel-src> <out-dir> <image.ppm>
#
# Starts from the arm64 defconfig, builds in virtio-gpu, drm_panic with the
# image and the KUnit driver emulation, and turns off the boot logo. Set
# LLVM=0 to build with GCC and CROSS_COMPILE.
set -eu

[ $# -eq 3 ] || { echo "usage: $0 <kernel-src> <out-dir> <image.ppm>" >&2; exit 1; }
src=$(realpath "$1")
mkdir -p "$2"
out=$(realpath "$2")
ppm=$(realpath "$3")

if [ "${LLVM:-1}" = 0 ]; then
	kmake() { make -C "$src" ARCH=arm64 CROSS_COMPILE="${CROSS_COMPILE:-aarch64-linux-gnu-}" O="$out" "$@"; }
else
	kmake() { make -C "$src" ARCH=arm64 LLVM=1 O="$out" "$@"; }
fi

kmake defconfig
"$src/scripts/config" --file "$out/.config" \
	-e DRM -e DRM_VIRTIO_GPU -e VIRTIO_PCI -e VIRTIO_BLK -e DEVTMPFS \
	-e DRM_PANIC --set-str DRM_PANIC_SCREEN user --set-str DRM_PANIC_IMAGE "$ppm" \
	-e DEBUG_FS -e MAGIC_SYSRQ -e KUNIT -e DRM_PANIC_IMAGE_KUNIT_TEST \
	-d LOGO -d CMDLINE_FORCE
kmake olddefconfig

for opt in DRM_PANIC DRM_PANIC_HAS_IMAGE DRM_VIRTIO_GPU DRM_PANIC_IMAGE_KUNIT_TEST; do
	grep -q "^CONFIG_$opt=y" "$out/.config" || { echo "CONFIG_$opt did not stick" >&2; exit 1; }
done

kmake -j"$(nproc)" Image
echo "kernel: $out/arch/arm64/boot/Image"
