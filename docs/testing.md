# Testing in QEMU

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
