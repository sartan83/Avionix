#!/usr/bin/env python3
"""Generate deterministic Avionix serial captures (*.avcap) for tests and FakeSource demos.

Frame layout (README "Serial Communication"):
  A5 A5 A5 A5 | counter u8 | N u8 | N x (id u8, reserve 0, data u32 LE, factor u32 LE) | checksum u16 LE | 55
Checksum = 16-bit sum of counter, N and, for each block, id + data bytes + factor bytes
(the reserve byte and blocks with unknown IDs are not summed) -- this mirrors the legacy Process_message implementation.

Capture file: b"AVCAP1\\0\\0" then records of (u32 delayMs, u32 length, payload), little-endian.
"""
import argparse
import math
import random
import struct
from pathlib import Path

MAGIC = b"AVCAP1\0\0"
MAX = {1: 1000, 2: 400, 3: 800, 4: 800, 5: 400, 6: 400, 7: 400, 8: 400,
       9: 100, 10: 20, 11: 1000, 12: 1000, 13: 100, 14: 400, 15: 400}


def frame(counter, blocks, corrupt=None):
    body = bytearray([counter & 0xFF, len(blocks)])
    checksum = (counter & 0xFF) + len(blocks)
    for ident, data, factor in blocks:
        raw = struct.pack("<BBII", ident, 0, data, factor)
        body += raw
        if 0x01 <= ident <= 0x0F or 0x11 <= ident <= 0x1F:  # unknown IDs are not summed
            checksum += ident + sum(raw[2:])
    checksum &= 0xFFFF
    if corrupt == "checksum":
        checksum ^= 0x0101
    out = bytearray(b"\xa5" * 4) + body + struct.pack("<H", checksum) + b"\x55"
    if corrupt == "header":
        out[1] = 0x00
    if corrupt == "footer":
        out[-1] = 0x00
    return bytes(out)


def engine_values(t):
    """Smooth, plausible engine readings for time t (seconds)."""
    ramp = min(1.0, t / 10.0)
    return {
        1: 350 + 300 * ramp + 20 * math.sin(t),          # oil pressure
        2: 90 + 150 * ramp + 5 * math.sin(t / 3),          # oil temperature
        3: 100 + 400 * ramp,                               # fuel flow
        4: max(0.0, 780 - 12 * t),                         # fuel (draining)
        5: 200 + 150 * ramp,                               # EGT
        6: 50 + 250 * ramp + 10 * math.sin(2 * t),         # torque
        7: 120 + 200 * ramp,                               # indicated power
        8: 20 + 30 * ramp,                                 # frictional power
        9: 30 + 10 * ramp,                                 # thermal efficiency
        10: 14.7 + math.sin(t / 2),                        # air fuel ratio
        11: 100 + 700 * ramp + 30 * math.sin(t),           # motor speed
        12: 50 + 400 * ramp,                               # output air speed
        13: 5 + 3 * abs(math.sin(5 * t)),                  # vibration
        14: 60 + 80 * ramp,                                # body temp
        15: 25 + 2 * math.sin(t / 10),                     # air temp
    }


def blocks_for(t, rng, error_ids):
    blocks = []
    for ident, value in engine_values(t).items():
        value = max(0.0, min(MAX[ident], value))
        factor = rng.choice([10, 100, 1000])
        blocks.append((ident, int(round(value * factor)), factor))
    for ident in range(0x11, 0x20):
        blocks.append((ident, 1 if ident in error_ids else 0, 1))
    return blocks


def session(frames, interval_ms, seed):
    rng = random.Random(seed)
    chunks = []
    for i in range(frames):
        t = i * interval_ms / 1000.0
        errors = set()
        if 100 <= i < 140:
            errors.add(0x15)  # EGT sensor error
        if 200 <= i < 230:
            errors.update({0x11, 0x1b})  # oil pressure + motor speed errors
        chunks.append((0 if i == 0 else interval_ms, frame(i, blocks_for(t, rng, errors))))
    return chunks


def write(path, chunks):
    with open(path, "wb") as f:
        f.write(MAGIC)
        for delay, data in chunks:
            f.write(struct.pack("<II", delay, len(data)))
            f.write(data)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out-dir", default=str(Path(__file__).resolve().parent.parent / "tests" / "data"))
    args = ap.parse_args()
    out = Path(args.out_dir)
    out.mkdir(parents=True, exist_ok=True)

    # 1. Frame-aligned 15 s session at 20 Hz (one frame per read), used by the UI demo.
    aligned = session(300, 50, seed=83)
    write(out / "engine_run.avcap", aligned)

    # 2. Same stream re-chunked at random boundaries (split + coalesced frames), as a real UART delivers it.
    rng = random.Random(7)
    stream = b"".join(d for _, d in aligned[:60])
    frag, pos = [], 0
    while pos < len(stream):
        n = rng.randint(1, 400)
        frag.append((5, stream[pos:pos + n]))
        pos += n
    write(out / "engine_run_fragmented.avcap", frag)

    # 3. Malformed frames interleaved with good ones (one frame per read).
    good = lambda c: frame(c, [(0x01, 5000, 10), (0x0b, 7000, 10)])
    bad = [
        (0, good(1)),
        (10, frame(2, [(0x01, 9999, 10)], corrupt="checksum")),
        (10, frame(3, [(0x01, 1234, 10)], corrupt="header")),
        (10, frame(4, [(0x01, 1234, 10)], corrupt="footer")),
        (10, good(4)),                                   # valid
        (10, good(4)),                                   # duplicate counter -> dropped
        (10, frame(5, [(0x01, 20000, 10)])),             # 2000 > max 1000 -> value ignored
        (10, frame(6, [(0x01, 100, 0)])),                # factor 0 -> value ignored
        (10, frame(7, [(0x30, 1, 1), (0x02, 1234, 10)])),  # unknown id skipped
        (10, frame(8, [(0x01, 0x80FF, 0x80)])),          # bytes >= 0x80 (legacy sign-extension bug)
        (10, b"\xa5\xa5\xa5"),                           # truncated
    ]
    write(out / "malformed.avcap", bad)


if __name__ == "__main__":
    main()
