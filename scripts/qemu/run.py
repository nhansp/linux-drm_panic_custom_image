#!/usr/bin/env python3
"""Boot a test kernel in QEMU, let /init act as a compositor, and grab the panic.

usage: run.py <Image> <initramfs.cpio> <out-dir> [--size WxH] [--kunit] [--headless] [--keep]

The guest comes up at --size (default 1920x1080), /init takes the screen with
its own framebuffer and draws a desktop, then triggers sysrq-c. The desktop and
the panic screen are saved as desktop.png and panic.png in <out-dir>.

With --kunit the drm_panic_image_emul suite runs at boot, its result is
printed, and the decoded driver screens are extracted into <out-dir>/emul.
With --keep the QEMU window stays open on the panic screen.
"""
import argparse
import json
import os
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.realpath(__file__))
sys.stdout.reconfigure(line_buffering=True)

ap = argparse.ArgumentParser()
ap.add_argument("kernel")
ap.add_argument("initramfs")
ap.add_argument("out")
ap.add_argument("--size", default="1920x1080")
ap.add_argument("--kunit", action="store_true")
ap.add_argument("--headless", action="store_true")
ap.add_argument("--keep", action="store_true")
ap.add_argument("--timeout", type=int, default=900)
args = ap.parse_args()

w, h = args.size.split("x")
os.makedirs(args.out, exist_ok=True)
sock, serial = f"{args.out}/qmp.sock", f"{args.out}/serial.log"
for p in (sock, serial):
    if os.path.exists(p):
        os.unlink(p)

append = [f"console=tty0 console=ttyAMA0 video=Virtual-1:{args.size} panic=0 rdinit=/init",
          f"desktop_mode={args.size}"]
cmd = ["qemu-system-aarch64", "-M", "virt", "-cpu", "max", "-smp", "4", "-m", "2G",
       "-accel", "tcg,thread=multi", "-kernel", args.kernel, "-initrd", args.initramfs,
       "-device", f"virtio-gpu-pci,xres={w},yres={h}",
       "-serial", f"file:{serial}", "-qmp", f"unix:{sock},server,nowait", "-no-reboot"]
cmd += ["-display", "none"] if args.headless else ["-display", "gtk,zoom-to-fit=on"]

disk = f"{args.out}/emul.img"
if args.kunit:
    with open(disk, "wb") as f:
        f.truncate(160 << 20)
    cmd += ["-drive", f"file={disk},format=raw,if=virtio"]
    append.append("kunit.filter_glob=drm_panic_image_emul")
else:
    append.append("kunit.enable=0")
cmd += ["-append", " ".join(append)]

qemu_log = open(f"{args.out}/qemu.log", "w")
qemu = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=qemu_log, stderr=subprocess.STDOUT,
                        start_new_session=True)


def log():
    try:
        return open(serial, errors="replace").read()
    except FileNotFoundError:
        return ""


def qmp(command):
    s = socket.socket(socket.AF_UNIX)
    s.connect(sock)
    f = s.makefile("rw")
    f.readline()
    f.write(json.dumps({"execute": "qmp_capabilities"}) + "\n")
    f.flush()
    f.readline()
    f.write(json.dumps(command) + "\n")
    f.flush()
    reply = f.readline()
    s.close()
    return reply


def shot(name):
    qmp({"execute": "screendump",
         "arguments": {"filename": os.path.realpath(f"{args.out}/{name}"), "format": "png"}})
    print(f"saved {args.out}/{name}")


ok = False
desktop = False
t0 = time.time()
while time.time() - t0 < args.timeout:
    text = log()
    if not desktop and "desktop up" in text:
        time.sleep(2)
        shot("desktop.png")
        desktop = True
    if "end Kernel panic" in text:
        time.sleep(3)
        shot("panic.png")
        ok = True
        break
    if qemu.poll() is not None:
        break
    time.sleep(1)

text = log()
for line in text.splitlines():
    line = line.split("] ", 1)[-1]
    if line.startswith("init: ") or "# Totals" in line or "not ok" in line:
        print(line)

if not args.keep or not ok:
    qemu.terminate()
    qemu.wait()

if args.kunit and ok:
    subprocess.run([sys.executable, f"{HERE}/extract.py", disk, f"{args.out}/emul"], check=True)

if not ok:
    print("no panic screen within the timeout" if qemu.returncode is None else "QEMU exited early")
    sys.exit(1)
