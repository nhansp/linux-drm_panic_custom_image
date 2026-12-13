# The picture

## Preparing it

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

## How it is laid out

The picture is sized the way the QR code panic screen sizes its code. It fills
a square that is three quarters as long as the screen's shorter side, keeping
its own proportions, and the message goes below it with the same spacing the
QR screen uses. When the picture has to shrink, each screen pixel takes the
nearest pixel of the picture. When it has to grow, neighbouring pixels are
blended, so it doesn't turn blocky.

The `uname -a` text wraps at spaces onto as many as seven lines, the height of
Tux. It stops before it reaches the picture. When there isn't room for even
one word, it's left out.
