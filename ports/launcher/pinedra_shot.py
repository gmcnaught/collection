#!/usr/bin/env python3
"""pinedra_shot.py - A screenshot of what a Pinedra core shows, in place of the one MiSTer's main
program saved (ports/launcher/pinedrad.sh starts it).

    pinedra_shot.py FILE.png     the picture taken now; once main has finished writing FILE.png,
                                 it is replaced by that picture
    pinedra_shot.py - OUT.png    the picture taken now, written to OUT.png (a check)

MiSTer's main program takes a screenshot (Win + Print Screen, or "screenshot" written to
/dev/MiSTer_cmd) out of the buffer MiSTer's own scaler keeps in memory at 0x2000_0000. Pinedra's
framework has a scaler of its own, which reads the core's framebuffer as it goes and keeps no
such buffer, so main saves whatever an earlier core left there (the menu core's noise under a
game's name). The core's own picture is in its memory: the framebuffer the screen
took last (control block 0x2008 [63:32], cores of identity 6 on), of the
size the last frame's descriptor names (0x180: width, height, stride), 0xAARRGGBB a pixel.

The picture is the game's as it drew it, not as the scaler shows it: its own size, and 640 x 240
(the 240p mode) with every line twice. Exit status 0 when FILE.png was replaced or OUT.png
written, 1 when no Pinedra core is there or it has shown nothing yet (FILE.png stays main's), 3
when another run of this script has FILE.png in hand.
"""
import mmap
import os
import struct
import sys
import time
import zlib

CTRL = 0x31000000
WINDOW = (0x30000000, 0x40000000)       # the core's memory
PNDR, PES2 = 0x52444E50, 0x32534550     # the cores' identities: OpenGL 1, and the profile for OpenGL ES 2
SHOW = 0x574F4853


def copy(fd, base, size, page):
    """SIZE bytes of the memory behind FD from address BASE."""
    start = base & ~(page - 1)
    span = (base - start + size + page - 1) // page * page
    with mmap.mmap(fd, span, mmap.MAP_SHARED, mmap.PROT_READ, offset=start) as m:
        with memoryview(m) as v:
            return bytes(v[base - start:base - start + size])


def capture(mem="/dev/mem"):
    """(width, height, stride, bytes) of the framebuffer on the screen, or None."""
    fd = os.open(mem, os.O_RDONLY | os.O_SYNC)
    try:
        ctl = mmap.mmap(fd, 0x3000, mmap.MAP_SHARED, mmap.PROT_READ, offset=CTRL)
        ident, version = struct.unpack_from("<II", ctl, 0x10)
        if ident not in (PNDR, PES2):
            return None
        shown = struct.unpack_from("<Q", ctl, 0x2008)[0] >> 32
        if ident == PES2:
            # its driver draws every picture as a render target, so the descriptor below is hardly ever
            # that of the screen. It notes the size in its own page (0x1020, after the GL driver's words): "SHOW", size, stride
            for _ in range(60):
                tag, size, stride = struct.unpack_from("<3I", ctl, 0x1020)
                if tag == SHOW and shown:
                    break
                time.sleep(0.004)
                shown = struct.unpack_from("<Q", ctl, 0x2008)[0] >> 32
            else:
                return None
            width, height, base = size & 0xFFFF, size >> 16, shown
        else:
            # the size: the descriptor of the last frame ended that went to the screens (a render
            # target's frame, word 2 bit 34, has another)
            for _ in range(60):
                w0, w1, w2 = struct.unpack_from("<3Q", ctl, 0x180)
                if (w0 & 0xFFFFFFFF) == 0x46524D50 and not (w2 >> 34) & 1:
                    break
                time.sleep(0.004)
            else:
                return None
            width, height, stride = (w1 >> 32) & 0xFFFF, w1 >> 48, w2 & 0xFFFFFFFF
            base = shown if version >= 6 else 0
            if not base:
                base = w1 & 0xFFFFFFFF  # nothing shown yet, or an older core: the frame last ended
        if not (0 < width <= 4096 and 0 < height <= 4096 and stride >= 4 * width
                and WINDOW[0] <= base and base + stride * height <= WINDOW[1]):
            return None
        page = mmap.PAGESIZE
        if ident == PES2:
            # A slow copy may be of two pictures: the buffer is drawn again two pictures later. The
            # driver counts them at 0x101C; a copy during which the count stood still is of one picture
            try:
                wc = os.open("/dev/mem_wc", os.O_RDONLY)        # three times as fast
            except OSError:
                wc = fd
            best = None
            for _ in range(12):
                count = struct.unpack_from("<I", ctl, 0x101C)[0]
                base = struct.unpack_from("<I", ctl, 0x200C)[0]
                if not (WINDOW[0] <= base and base + stride * height <= WINDOW[1]):
                    continue
                data = copy(wc, base, stride * height, page)
                count = (struct.unpack_from("<I", ctl, 0x101C)[0] - count) & 0xFFFFFFFF
                if best is None or count < best[0]:
                    best = count, data
                if count == 0:
                    break
            if wc != fd:
                os.close(wc)
            if best is None:
                return None
            data = best[1]
        else:
            data = copy(fd, base, stride * height, page)        # at once
        return width, height, stride, data
    finally:
        os.close(fd)


def png(width, height, stride, data):
    """The PNG file (8-bit RGB) of rows of 0xAARRGGBB words, little-endian, stride bytes a row."""
    double = width * 5 >= height * 11           # 640 x 240: every line twice
    rows = bytearray()
    line = bytearray(1 + 3 * width)             # filter 0, then R G B
    for y in range(height):
        row = data[y * stride:y * stride + 4 * width]
        line[1::3] = row[2::4]
        line[2::3] = row[1::4]
        line[3::3] = row[0::4]
        rows += line
        if double:
            rows += line

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    head = struct.pack(">IIBBBBB", width, height * (2 if double else 1), 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(bytes(rows), 6)) + chunk(b"IEND", b"")


def settled(path, limit=10.0):
    """Waits until PATH is there and has stopped growing (main has written it); False after LIMIT s."""
    end = time.time() + limit
    last, since = -1, time.time()
    while time.time() < end:
        try:
            size = os.path.getsize(path)
        except OSError:
            size = -1
        if size != last:
            last, since = size, time.time()
        elif size > 0 and time.time() - since >= 0.4:
            return True
        time.sleep(0.05)
    return False


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "-":
        shot = capture()
        if not shot:
            return 1
        with open(sys.argv[2], "wb") as f:
            f.write(png(*shot))
        return 0
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    path = sys.argv[1]
    # One file, one replacement: a core's first screenshot is announced twice (its folder is new,
    # and the file in it), and two of these at once took each other's file away (the screenshot
    # was gone). Whoever makes the lock first does it; the other leaves with status 3.
    lock = "/tmp/pndshot." + os.path.basename(path) + ".lock"
    try:
        os.close(os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY))
    except FileExistsError:
        return 3
    tmp = "%s.%d.pnd" % (path, os.getpid())
    try:
        shot = capture()                # first: the picture of the moment the key was pressed
        if not shot or not settled(path):
            return 1
        with open(tmp, "wb") as f:
            f.write(png(*shot))
            f.flush()
            os.fsync(f.fileno())
        os.remove(path)                 # not a rename over it: older kernels' exFAT leaked the clusters
        os.rename(tmp, path)
        return 0
    finally:
        for leftover in (tmp, lock):
            try:
                os.remove(leftover)
            except OSError:
                pass


if __name__ == "__main__":
    sys.exit(main())
