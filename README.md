# linux-drm_panic_custom_image

When the Linux kernel panics on a machine with a graphical desktop, drm_panic
replaces whatever is on screen with a short message and an ASCII Tux. These
patches let you add a full-colour picture of your own to that screen.

## What you get

The panic screen keeps its usual message and ASCII Tux, and gains two things:

- **Your picture**, drawn above the message. It's built into the kernel from a
  file you choose when you configure the kernel.
- **The output of `uname -a`**, printed to the right of Tux, so the screen
  shows which kernel crashed.

The picture is sized the way the QR code panic screen sizes its code. It fills
a square that is three quarters as long as the screen's shorter side, keeping
its own proportions, and the message goes below it with the same spacing the
QR screen uses. When the picture has to shrink, each screen pixel takes the
nearest pixel of the picture. When it has to grow, neighbouring pixels are
blended, so it doesn't turn blocky.

The `uname -a` text wraps at spaces onto as many as seven lines, the height of
Tux. It stops before it reaches the picture. When there isn't room for even
one word, it's left out.

The patches don't touch the boot logo. Your picture only appears when the
kernel panics.

The picture is drawn through the same paths as the rest of the panic screen,
so any driver that can show the panic screen should show the picture too. If
the picture file isn't valid, the kernel prints a warning at boot and falls
back to the normal panic screen.

## The patches

drm_panic's drawing code moved to a new file in 7.4, so there are two sets:

| Directory | For kernels | Drawing code lives in |
|---|---|---|
| `patches/7.0-7.3` | 7.0, 7.1, 7.2 and 7.3 | `drivers/gpu/drm/drm_panic.c` |
| `patches/7.4` | 7.4-rc1 | `drivers/gpu/drm/drm_panic_helper.c` |

Both sets contain the same three patches:

1. **The picture.** This patch also adjusts drm_panic's existing KUnit test,
   which would otherwise fail because it expects only black and white pixels.
2. **`uname -a` next to Tux.**
3. **A test suite** that imitates how real graphics drivers hand their screen
   to drm_panic. You only need it to run the tests described below.

To apply a set, run `git am patches/<directory>/*.patch` in the kernel tree,
or use `patch -p1` if the tree isn't a git checkout.

## Preparing your picture

The kernel reads the picture as a binary PPM file with 8-bit colour. The
`mkppm.sh` script converts a photo into that format and shrinks it to a
sensible size:

```sh
scripts/mkppm.sh photo.jpg panic.ppm            # at most 1080x1080
scripts/mkppm.sh photo.jpg panic.ppm 810x810    # smaller, enough for 1080p screens
```

Size matters because the kernel keeps the picture uncompressed, at 3 bytes per
pixel, so an 810x1080 picture adds 2.6 MB. On 7.0 to 7.3 the picture is stored
in the `drm` module, and on 7.4 in `drm_kms_helper`. If those are built into
the kernel, the picture is part of the kernel image instead.

A larger picture doesn't look any better, because the kernel never draws it
bigger than the square it fits into. That square is 810 pixels on a 1080p
screen, and 1080 pixels on a phone that is 1440 pixels wide.

## Configuring the kernel

Set these options:

```
CONFIG_DRM_PANIC=y
CONFIG_DRM_PANIC_SCREEN="user"
CONFIG_DRM_PANIC_IMAGE="/absolute/path/to/panic.ppm"
```

A relative path is read from the kernel source tree.

The picture only shows on the `user` panic screen. Ubuntu's kernel uses that
screen already. Arch's uses the QR code screen instead, so there you need to
set `CONFIG_DRM_PANIC_SCREEN="user"` or boot with `drm.panic_screen=user`.

The background and text colours still come from
`CONFIG_DRM_PANIC_BACKGROUND_COLOR` and `CONFIG_DRM_PANIC_FOREGROUND_COLOR`.

To see the result, you can crash the machine on purpose with
`echo c > /proc/sysrq-trigger`. If the kernel has `CONFIG_DRM_PANIC_DEBUG`,
debugfs also offers a `drm_panic_plane_*` file per display plane that draws
the panic screen without crashing. Under Secure Boot, though, kernel lockdown
stops you from writing to debugfs.

Like any kernel you build yourself, this one has to be signed with a key
enrolled in MOK before it will boot under Secure Boot.

## Testing in QEMU

You can try the patches without crashing your own machine. The scripts in
`scripts/qemu` build an arm64 kernel and boot it in QEMU with a small program
that behaves like a desktop. That program takes over the screen with its own
framebuffer, draws a fake desktop on it, and crashes the kernel five seconds
later. This is what happens on a real desktop system, where the panic screen
has to be drawn into the desktop's own framebuffer.

```sh
scripts/qemu/build-kernel.sh ~/linux out/kernel panic.ppm
scripts/qemu/build-initramfs.sh ~/linux out/initramfs
scripts/qemu/run.py out/kernel/arch/arm64/boot/Image out/initramfs/initramfs.cpio out/run \
	--size 1080x2400 --kunit
```

`run.py` opens a QEMU window and saves screenshots of the desktop and of the
panic screen as `desktop.png` and `panic.png`. Its options:

| Option | What it does |
|---|---|
| `--size WxH` | Sets the screen resolution. The default is 1920x1080. |
| `--kunit` | Also runs the test suite from patch 3 and prints its result. The screen drawn for each imitated driver is saved in `out/run/emul/`, together with a contact sheet that shows them all side by side. |
| `--headless` | Runs without a window. |
| `--keep` | Leaves the window open on the panic screen. |

The test suite sets up a screen buffer the way a driver does when a desktop
owns the screen. It draws the panic screen into that buffer and then reads it
back. These are the buffers it imitates:

| Driver | Layout | Where the buffer lives | Colour depth |
|---|---|---|---|
| i915 | Linear | System memory pages | 8-bit |
| i915 | Linear | System memory pages | 10-bit |
| i915 | Y-tiled | Mapped into the kernel | 8-bit |
| i915 | Y-tiled | System memory pages | 8-bit |
| i915 | 4-tiled | System memory pages | 8-bit |
| xe | 4-tiled | System memory pages | 8-bit |
| xe | 4-tiled | Video memory | 8-bit |
| xe | Linear | Video memory | 10-bit |
| amdgpu | Linear | Video memory, written through the card's registers | 8-bit |
| amdgpu | Linear | Video memory, written through the card's registers | 10-bit |
| amdgpu | Linear | Video memory mapped into the kernel | 8-bit |
| virtio-gpu | Linear | Shared memory pages | 8-bit |

Each of these is tested at 1920x1080 and at 640x480. To pass, the screen that
is read back has to match a plain linear drawing pixel for pixel. Nothing may
be written outside the visible screen either.

To run the scripts you need these tools:

| Tool | Used for |
|---|---|
| `qemu-system-aarch64` | Running the test kernel |
| clang and lld | Building the kernel. To build with GCC instead, set `LLVM=0` and point `CROSS_COMPILE` at your toolchain. |
| `aarch64-linux-gnu-gcc` | Building the fake desktop |
| Python 3 with Pillow | Running `run.py` and saving the screens |
| ImageMagick | Converting photos with `mkppm.sh` |

## What has been tested

| Kernel | Result |
|---|---|
| 7.0 and 7.4-rc1 | Built with `build-kernel.sh` and run with `run.py --kunit`. All 24 test cases pass, and a real panic over the fake desktop shows the picture at 1920x1080 and at 1080x2400. |
| 7.1, 7.2 and 7.3 | The patches apply cleanly, but these kernels haven't been built. |
| Real hardware | Nothing has been tried yet. |

## Known limits

| Limit | What happens |
|---|---|
| Rotated screens | drm_panic doesn't know about screen rotation. On a panel that is mounted sideways, as in some tablets, the whole panic screen comes out sideways. The unpatched panic screen behaves the same way. |
| Compressed Intel framebuffers | If i915 can't turn off a framebuffer's compression at panic time, the whole panic screen comes out garbled, text included. That's unpatched behaviour as well, and the tests don't cover it. |
| What the tests can't see | They check the drawing code, not real hardware. Cache flushes, real video memory and register timing are beyond what they can catch. |
