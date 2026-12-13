# linux-drm_panic_custom_image

Kernel patches that show your own full-colour image on the drm_panic screen,
the screen Linux draws over the desktop when the kernel panics.

## What the patches do

- `CONFIG_DRM_PANIC_IMAGE` takes the path to a binary PPM. The image is built
  into the kernel and drawn above the panic message on the `user` panic screen.
- The image is scaled into the viewport the QR code screen uses: a square
  three quarters the length of the screen's shorter side. Shrinking takes the
  nearest pixel and enlarging blends neighbours (bilinear). The message sits
  below the image with the QR screen's spacing: two fifths of the spare height
  above the image, one fifth between, two fifths below.
- The output of `uname -a` is printed to the right of the ASCII Tux. It wraps
  at spaces over at most seven lines, Tux's height, stops short of the image,
  and is left out when not even one word fits.
- The image is independent of `CONFIG_LOGO`, so the boot console stays as it
  is.
- The image is drawn the same way as the rest of the panic screen: through the
  driver's `set_pixel` callback, its mapped buffer, or its page list. Every
  driver that supports drm_panic should show it.

If the PPM isn't valid, the kernel prints a warning at boot and shows the
stock screen.

## Patches

| Directory | Kernels | drm_panic drawing code lives in |
|---|---|---|
| `patches/7.4` | 7.4-rc1 | `drivers/gpu/drm/drm_panic_helper.c` |
| `patches/7.0-7.3` | 7.0, 7.1, 7.2 and 7.3 | `drivers/gpu/drm/drm_panic.c` |

Each directory holds the same three patches:

1. The image itself. This patch also relaxes the upstream drm_panic KUnit
   test, which otherwise expects only black and white pixels.
2. `uname -a` next to Tux.
3. A KUnit suite that emulates the drivers' scanout buffers. You only need it
   for testing.

Apply them with `git am patches/<dir>/*.patch`, or with `patch -p1` outside
git. The 7.0-7.3 set applies cleanly to all four tags.

## Making the image

```sh
scripts/mkppm.sh photo.jpg panic.ppm            # fits it in 1080x1080
scripts/mkppm.sh photo.jpg panic.ppm 810x810    # smaller, for 1080p screens
```

The kernel stores the image uncompressed at 3 bytes per pixel, so a 810x1080
image adds 2.6 MB to whatever holds drm_panic. That is the drm module on
7.0-7.3 and the drm_kms_helper module on 7.4, or the kernel image itself when
they're built in. A source larger than the biggest viewport you will see gains
nothing. The viewport is 810 pixels at 1080p and 1080 pixels on a 1440 pixel
wide phone.

## Configuring the kernel

```
CONFIG_DRM_PANIC=y
CONFIG_DRM_PANIC_SCREEN="user"
CONFIG_DRM_PANIC_IMAGE="/absolute/path/to/panic.ppm"
```

A relative path is taken from the kernel source tree. The image only appears
on the `user` screen, so a kernel that defaults to `qr_code` needs either
`CONFIG_DRM_PANIC_SCREEN="user"` or `drm.panic_screen=user` on the command
line. Arch's kernel defaults to `qr_code` and Ubuntu's to `user`. The
background and foreground colours still come from
`CONFIG_DRM_PANIC_BACKGROUND_COLOR` and `CONFIG_DRM_PANIC_FOREGROUND_COLOR`.

To see the screen on a running machine, `echo c > /proc/sysrq-trigger` panics
it for real. With `CONFIG_DRM_PANIC_DEBUG`, each plane also gets a
`drm_panic_plane_*` file in debugfs that draws the screen without crashing.
Kernel lockdown blocks writes to debugfs under Secure Boot, though.

A kernel you build yourself has to be signed with a key enrolled in MOK to
boot under Secure Boot, as with any custom kernel. These patches don't change
that.

## Testing in QEMU

The scripts in `scripts/qemu` build an arm64 kernel with virtio-gpu and boot
it with an initramfs whose `/init` behaves like a compositor. It takes the
screen as DRM master with its own framebuffer, draws a desktop, and triggers
`sysrq-c` five seconds later. That is the situation on a normal desktop
system, where the panic has to draw into the compositor's buffer.

```sh
scripts/qemu/build-kernel.sh ~/linux out/kernel panic.ppm
scripts/qemu/build-initramfs.sh ~/linux out/initramfs
scripts/qemu/run.py out/kernel/arch/arm64/boot/Image out/initramfs/initramfs.cpio out/run \
	--size 1080x2400 --kunit
```

`run.py` opens a QEMU window and saves `desktop.png` and `panic.png`. With
`--kunit` it also runs the emulation suite at boot, prints its result, and
writes each emulated driver's screen to `out/run/emul/`, with a contact sheet.
Use `--headless` to run without a window and `--keep` to leave the window open
on the panic screen.

The emulation suite draws the panic screen into scanout buffers set up the way
the drivers hand them to drm_panic when a compositor owns the framebuffer:

| Driver | Emulated cases |
|---|---|
| i915 | linear pages; linear pages at XRGB2101010; DPT Y-tile mapped; DPT Y-tile pages; DPT 4-tile pages |
| xe | 4-tile system pages; 4-tile VRAM; linear VRAM at XRGB2101010 |
| amdgpu | VRAM through `MM_INDEX`/`MM_DATA` at XRGB8888 and XRGB2101010; mapped VRAM as iomem |
| virtio-gpu | shmem pages |

Each case runs at 1920x1080 and at 640x480. The scanned-out result has to
match a linear render exactly, with nothing written outside the screen or into
pitch or tile padding.

The scripts need `qemu-system-aarch64`, clang and lld (or set `LLVM=0` and
`CROSS_COMPILE`), `aarch64-linux-gnu-gcc` for the static `/init`, Python 3
with Pillow, and ImageMagick for `mkppm.sh`.

## What has been tested

- 7.0 and 7.4-rc1, built with `scripts/qemu/build-kernel.sh` and run with
  `run.py --kunit` in QEMU (arm64, virtio-gpu): all 24 emulation cases pass,
  and the real panic over the compositor's buffer shows the image at
  1920x1080 and 1080x2400.
- 7.1, 7.2 and 7.3: the 7.0-7.3 patches apply cleanly. They weren't built.
- Nothing has run on real hardware yet.

## Limits

- The input has to be a P6 PPM with 8-bit channels. `mkppm.sh` produces that
  from anything ImageMagick reads.
- drm_panic doesn't handle rotated panels, so a portrait panel mounted
  sideways shows the whole screen sideways. This is upstream behaviour.
- When i915 can't turn off a framebuffer's CCS compression at panic time, the
  panic screen comes out garbled, text included. This is upstream behaviour
  too, and the emulation doesn't cover it.
- The emulation checks the drawing logic, not real hardware: cache flushes,
  real VRAM and register timing are out of its reach.
