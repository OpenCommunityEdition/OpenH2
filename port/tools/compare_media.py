"""Compare RGBA8 surfaces and event-aligned PCM without desktop media libraries."""

import math
import struct
import zlib


def surface(image):
    width, height = image["width"], image["height"]
    if any(type(n) is not int or n <= 0 for n in (width, height)):
        raise ValueError("invalid surface dimensions")
    pixels = bytes.fromhex(image["rgba"])
    if len(pixels) != width * height * 4:
        raise ValueError("incomplete RGBA8 surface")
    return width, height, pixels


def write_png(path, width, height, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    with path.open("xb") as stream:
        stream.write(b"\x89PNG\r\n\x1a\n")
        stream.write(chunk(b"IHDR", header))
        stream.write(chunk(b"IDAT", zlib.compress(rows)))
        stream.write(chunk(b"IEND", b""))


def pixel_difference(expected, actual, path):
    width, height, left = expected
    _, _, right = actual
    if left == right:
        return None

    # A white mask also makes alpha-only changes visible. Each PNG row starts with filter 0.
    stride = 1 + width * 3
    mask = bytearray(stride * height)
    x0, y0, x1, y1, count = width, height, 0, 0, 0
    for i in range(0, len(left), 4):
        if left[i:i + 4] == right[i:i + 4]:
            continue
        y, x = divmod(i // 4, width)
        if not count:
            first = dict(x=x, y=y, expected=left[i:i + 4].hex(), actual=right[i:i + 4].hex())
        x0, x1 = min(x0, x), max(x1, x)
        y0, y1 = min(y0, y), max(y1, y)
        count += 1
        start = stride * y + 1 + 3 * x
        mask[start:start + 3] = b"\xff\xff\xff"
    write_png(path, width, height, mask)
    return dict(first_pixel=first, changed_pixels=count, bounds=[x0, y0, x1, y1], image=path.name)


def aligned_pcm(record, settings):
    channels, rate, count = settings["channels"], settings["sample_rate"], settings["frames"]
    if (not isinstance(channels, list) or not channels or
            not all(isinstance(c, str) and c.strip() for c in channels) or len(set(channels)) != len(channels)):
        raise ValueError("invalid channel layout")
    start, samples = record["event_sample"], record["samples"]
    if (not isinstance(samples, list) or type(start) is not int or start < 0 or
            any(type(n) is not int or n <= 0 for n in (rate, count)) or start + count > len(samples)):
        raise ValueError("missing or truncated PCM event window")
    for row in samples:
        if (not isinstance(row, list) or len(row) != len(channels) or
                any(type(v) is not int or not -32768 <= v <= 32767 for v in row)):
            raise ValueError("expected signed 16-bit PCM frames")
    return samples[start:start + count]


def measure(samples, rate):
    # Diagnostic estimates for isolated tone and impulse fixtures. Decisions use every sample.
    crossings = [i for i in range(1, len(samples)) if samples[i - 1] <= 0 < samples[i]]
    pitch = None
    if len(crossings) >= 2:
        pitch = rate * (len(crossings) - 1) / (crossings[-1] - crossings[0])
    energy = sum(v * v for v in samples)
    arrival = next((i for i, v in enumerate(samples) if v), None)
    decay = None
    if energy:
        remaining = energy
        for i, v in enumerate(samples):
            remaining -= v * v
            if remaining * 1000000 <= energy:
                if i + 1 < len(samples):
                    decay = i + 1 - arrival
                break
    return dict(arrival_sample=arrival, peak=max(map(abs, samples)),
                rms=math.sqrt(energy / len(samples)), pitch_hz=pitch, decay_60db_samples=decay)


def pcm_difference(left, right, settings):
    for start, (a, b) in enumerate(zip(left, right)):
        if a == b:
            continue
        channel = next(i for i in range(len(a)) if a[i] != b[i])
        end = start
        while end + 1 < len(left) and left[end + 1][channel] != right[end + 1][channel]:
            end += 1
        return dict(field="samples", channel=settings["channels"][channel],
                    sample_range=[start, end], expected=a[channel], actual=b[channel])
