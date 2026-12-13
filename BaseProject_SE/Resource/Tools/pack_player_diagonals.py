"""Pack supplied diagonal PNG sheets for runtime; does not render models or run the game."""
import hashlib
import json
import struct
from pathlib import Path

from PIL import Image
from atlas_codec import encode_pixels, decode_pixels

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Resource/Baked/PlayerDiagonals'
manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
width, height = manifest['frame_size']
frames = manifest['frames']
anchor_x, anchor_y = manifest['anchor']
assert (width, height, frames, anchor_x, anchor_y) == (192, 192, 8, 96, 144)
# Row = weapon * 4 + diagonal. Direction names are screen directions.
directions = ('SW', 'SE', 'NE', 'NW')
atlas = Image.new('RGBA', (width * frames, height * 8))
digest = hashlib.sha256((OUT / 'manifest.json').read_bytes())
digest.update(Path(__file__).read_bytes())
for weapon, name in enumerate(('PlayerSword', 'PlayerSpear')):
    for direction, name_direction in enumerate(directions):
        path = OUT / manifest['assets'][name]['sheets'][name_direction]['file']
        digest.update(path.read_bytes())
        sheet = Image.open(path).convert('RGBA')
        assert sheet.size == (width * frames, height), path
        assert all(sheet.crop((frame*width, 0, (frame+1)*width, height)).getbbox()
                   for frame in range(frames)), path
        atlas.paste(sheet, (0, (weapon*4+direction)*height))
identity = int(digest.hexdigest()[:16], 16)
magic = 0x31474450  # PDG1 + the existing lossless RGBA block encoding.
pixels = atlas.tobytes()
payload = encode_pixels(pixels)
assert decode_pixels(payload, atlas.width * atlas.height) == pixels
temporary = OUT / 'player-diagonals.bin.tmp'
temporary.write_bytes(struct.pack('<IIIIQ', magic, atlas.width, atlas.height, 8, identity) + payload)
temporary.replace(OUT / 'player-diagonals.bin')
(OUT / 'PlayerDiagonalLayout.h').write_text(f'''#pragma once
#include <cstdint>
namespace PlayerDiagonalAnimation
{{
constexpr unsigned AtlasWidth={atlas.width}, AtlasHeight={atlas.height}, Rows=8;
constexpr unsigned FrameSize={width}, Frames={frames}, AnchorX={anchor_x}, AnchorY={anchor_y};
constexpr std::uint32_t Magic=0x{magic:08x}u, FingerprintLow=0x{identity & 0xffffffff:08x}u, FingerprintHigh=0x{identity >> 32:08x}u;
// Rows per weapon: SW, SE, NE, NW (screen coordinates).
}}
''', encoding='utf-8')
print('PLAYER_DIAGONALS_PACKED', len(payload), f'{identity:016x}')
