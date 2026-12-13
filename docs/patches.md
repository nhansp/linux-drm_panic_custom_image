# The patches

drm_panic's drawing code moved to a new file in 7.4, so there are two sets:

| Directory | For kernels | Drawing code lives in |
|---|---|---|
| `patches/7.0-7.3` | 7.0, 7.1, 7.2 and 7.3 | `drivers/gpu/drm/drm_panic.c` |
| `patches/7.4` | 7.4-rc1 | `drivers/gpu/drm/drm_panic_helper.c` |

Both sets contain the same three patches:

1. **The picture.** This patch also adjusts drm_panic's existing KUnit test,
   which would otherwise fail because it expects only black and white pixels.
2. **`uname -a` next to Tux.** Stock drm_panic draws only Tux in that corner.
   This patch adds the version line of the running kernel to its right,
   wrapped over as many lines as Tux is tall. It shows even when no picture is
   configured, and it leaves the text out when not even one word fits beside
   Tux.
3. **A test suite** that imitates how real graphics drivers hand their screen
   to drm_panic. You only need it to run the tests described in
   [testing.md](testing.md).

To apply a set, run `git am patches/<directory>/*.patch` in the kernel tree,
or use `patch -p1` if the tree isn't a git checkout.

## How they behave

The patches don't touch the boot logo. Your picture only appears when the
kernel panics.

The picture is drawn through the same paths as the rest of the panic screen,
so any driver that can show the panic screen should show the picture too. If
the picture file isn't valid, the kernel prints a warning at boot and falls
back to the normal panic screen.
