"""Lossless RGBA run/literal blocks for the RAT3 atlas (no game execution)."""
import io
import struct
import numpy as np

MAGIC = 0x33544152
RAW_MAGIC = 0x32544152


def encode_pixels(raw):
    pixels = np.frombuffer(raw, dtype='<u4')
    starts = np.r_[0, np.flatnonzero(pixels[1:] != pixels[:-1]) + 1, len(pixels)]
    output = io.BytesIO()
    literal = 0
    for index in range(len(starts) - 1):
        start, end = int(starts[index]), int(starts[index + 1])
        if end - start < 3:
            continue
        if start > literal:
            output.write(struct.pack('<I', start - literal))
            output.write(raw[literal * 4:start * 4])
        output.write(struct.pack('<I', 0x80000000 | (end - start)))
        output.write(raw[start * 4:start * 4 + 4])
        literal = end
    if literal < len(pixels):
        output.write(struct.pack('<I', len(pixels) - literal))
        output.write(raw[literal * 4:])
    return output.getvalue()


def decode_pixels(payload, pixel_count):
    output = bytearray()
    offset = 0
    while len(output) < pixel_count * 4:
        if offset + 4 > len(payload):
            raise ValueError('Truncated atlas block')
        token = struct.unpack_from('<I', payload, offset)[0]
        offset += 4
        count = token & 0x7fffffff
        if not count or count > pixel_count - len(output) // 4:
            raise ValueError('Invalid atlas run length')
        size = 4 if token & 0x80000000 else count * 4
        if offset + size > len(payload):
            raise ValueError('Truncated atlas pixels')
        block = payload[offset:offset + size]
        output.extend(block * count if token & 0x80000000 else block)
        offset += size
    if offset != len(payload):
        raise ValueError('Trailing atlas bytes')
    return bytes(output)
