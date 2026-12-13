# Configuring the kernel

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

## Seeing the panic screen

To see the result, you can crash the machine on purpose with
`echo c > /proc/sysrq-trigger`. If the kernel has `CONFIG_DRM_PANIC_DEBUG`,
debugfs also offers a `drm_panic_plane_*` file per display plane that draws
the panic screen without crashing. Under Secure Boot, though, kernel lockdown
stops you from writing to debugfs.

## Secure Boot

Like any kernel you build yourself, this one has to be signed with a key
enrolled in MOK before it will boot under Secure Boot.
