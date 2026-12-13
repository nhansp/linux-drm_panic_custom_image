# linux-drm_panic_custom_image

When the Linux kernel panics on a machine with a graphical desktop, drm_panic
replaces whatever is on screen with a short message and an ASCII Tux. These
patches add two things to that screen, and neither is part of the stock
kernel:

- **Your picture**, in full colour, drawn above the panic message.
- **The output of `uname -a`**, printed to the right of Tux, so the screen
  shows which kernel crashed. Stock drm_panic prints nothing next to Tux.
  It shows even when no picture is configured.

## What it looks like

Captured in QEMU with a 1920x1080 and a 1080x1920 screen. The picture is a
screenshot of a chat message, drawn between Tux and the panic message.

<p>
  <img src="docs/screenshots/landscape.png" alt="Panic screen on a landscape 1920x1080 display" width="560">
  <img src="docs/screenshots/portrait.png" alt="Panic screen on a portrait 1080x1920 display" width="180">
</p>

## Quick start

Convert a photo into the format the kernel reads:

```sh
scripts/mkppm.sh photo.jpg panic.ppm
```

Apply the patch set that matches your kernel, from inside the kernel tree:

| Kernel | Patch set |
|---|---|
| 7.0, 7.1, 7.2 and 7.3 | `patches/7.0-7.3` |
| 7.4 | `patches/7.4` |

```sh
git am /path/to/this/repo/patches/7.0-7.3/*.patch
```

Then set these options and build the kernel:

```
CONFIG_DRM_PANIC=y
CONFIG_DRM_PANIC_SCREEN="user"
CONFIG_DRM_PANIC_IMAGE="/absolute/path/to/panic.ppm"
```

## Documentation

| Page | What it covers |
|---|---|
| [docs/patches.md](docs/patches.md) | What each patch does, and how to apply them |
| [docs/picture.md](docs/picture.md) | Preparing the picture, and how it is sized and placed on screen |
| [docs/configuration.md](docs/configuration.md) | Kernel options, and how to see the panic screen |
| [docs/testing.md](docs/testing.md) | Testing in QEMU, and what has been tested so far |
| [docs/limits.md](docs/limits.md) | Known limits |

## License

GPL-2.0, the same as the Linux kernel. See [LICENSE](LICENSE).
