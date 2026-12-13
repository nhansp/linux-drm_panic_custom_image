import os, sys, stat
out, init = sys.argv[1], sys.argv[2]
ino = [0x1000]
def entry(f, name, mode, data=b"", rdev=(0, 0)):
    ino[0] += 1
    hdr = "070701" + "".join("%08x" % v for v in (ino[0], mode, 0, 0, 1, 0, len(data), 0, 0, rdev[0], rdev[1], len(name) + 1, 0))
    b = hdr.encode() + name.encode() + b"\0"
    b += b"\0" * (-len(b) % 4) + data + b"\0" * (-len(data) % 4)
    f.write(b)
with open(out, "wb") as f:
    for d in ("dev", "proc", "sys"):
        entry(f, d, stat.S_IFDIR | 0o755)
    entry(f, "dev/console", stat.S_IFCHR | 0o600, rdev=(5, 1))
    entry(f, "init", stat.S_IFREG | 0o755, open(init, "rb").read())
    entry(f, "TRAILER!!!", 0)
