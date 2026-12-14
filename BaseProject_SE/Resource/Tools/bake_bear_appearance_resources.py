"""Convert bear_appearance props, keeping previous sprite IDs, pixels and metadata.

Uses the full baker's geometry/raster functions without its top-level bake pipeline.
No game build, launch or debug session is performed.
"""
import argparse
import ast
import hashlib
import io
import json
import math
import re
import struct
from pathlib import Path

import numpy as np
from PIL import Image
from atlas_codec import MAGIC, decode_pixels, encode_pixels
from bear_appearance_assets import bake_bear_appearance

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--only-entrance', action='store_true', help='Keep existing bear animation sprites and update only the entrance')
args = parser.parse_args()
args.only_sword = False
tool = Path(__file__).with_name('bake_resources.py')
manifest = json.loads((args.output / 'manifest.json').read_text(encoding='utf-8'))
if 'cave_entrance' not in manifest:
    raise ValueError('Outskirts base extension required; use full bake first')
raw = (args.output / 'world-atlas.bin').read_bytes()
magic, width, height, count, identity = struct.unpack_from('<IIIIQ', raw)
if magic != MAGIC or height != 8192 or width != 8192:
    raise ValueError('Unexpected base atlas; keep source outputs intact and inspect first')
records = [struct.unpack_from('<IIIIffff', raw, 24 + i * 32) for i in range(count)]
pixels = decode_pixels(raw[24 + count * 32:], width * height)
source_height = height
height = 8192
atlas = Image.new('RGBA', (8192, height))
atlas.paste(Image.frombytes('RGBA', (width, source_height), pixels))
if 'bear_appearance' in manifest:
    expected = manifest['bear_appearance']['first'] + sum(len(manifest['assets'][name]['frames']) for name in manifest['bear_appearance']['assets'])
    if count != expected:
        raise ValueError('Later atlas extension present; use full bake to preserve it')
    records = records[:manifest['bear_appearance']['first']]
    for name in manifest['bear_appearance']['assets']:
        manifest['assets'].pop(name, None)
# Clear only the previous trade extension when rebaking; the helper finds free tiles.
if 'bear_appearance' in manifest:
    for x,y,tw,th in manifest['bear_appearance']['tiles']:
        atlas.paste((0,0,0,0),(x,y,x+tw,y+th))
namespace = dict(args=args, np=np, Image=Image, io=io, json=json, math=math,
                 struct=struct, Path=Path, hashlib=hashlib, SIZE=192, SS=2,
                 ANCHOR=np.array([96, 144]) * 2, records=records, atlas=atlas,
                 manifest=manifest, ATLAS_W=8192, ATLAS_H=height)
tree = ast.parse(tool.read_text(encoding='utf-8-sig'))
definitions = ast.Module(body=[n for n in tree.body if isinstance(n, (ast.FunctionDef, ast.ClassDef))], type_ignores=[])
exec(compile(definitions, str(tool), 'exec'), namespace)
base_records = list(records)
bake_bear_appearance(namespace)
if len(records) != len(base_records):
    raise ValueError('Sprite count changed')
if not all(r[0] + r[2] <= 8192 and r[1] + r[3] <= height for r in records):
    raise ValueError('Trade-route atlas overflow')
sources = [p for folder in ('WildlifeCave',) for p in (args.source / folder).rglob('*') if p.suffix in ('.glb', '.json', '.csv')]
hashes = {str(p.relative_to(args.source)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
base_fingerprint = manifest.get('bear_appearance_base_fingerprint', manifest['fingerprint'])
manifest['bear_appearance_base_fingerprint'] = base_fingerprint
fingerprint = hashlib.sha256((base_fingerprint + json.dumps(hashes, sort_keys=True) +
                             tool.read_text(encoding='utf-8-sig') +
                             Path(__file__).read_text(encoding='utf-8') +
                             Path(__file__).with_name('bear_appearance_assets.py').read_text(encoding='utf-8') + Path(__file__).with_name('cave_entrance_assets.py').read_text(encoding='utf-8')).encode()).hexdigest()
identity = int(fingerprint[:16], 16)
header_path = args.output / 'AnimationLayout.h'
header = header_path.read_text(encoding='utf-8-sig')
header = re.sub(r'AtlasWidth=\d+', 'AtlasWidth=8192', header)
header = re.sub(r'AtlasHeight=\d+', 'AtlasHeight=8192', header)
header = re.sub(r'Count=\d+', f'Count={len(records)}', header)
header = re.sub(r'FingerprintLow=0x[0-9a-f]+u', f'FingerprintLow=0x{identity & 0xffffffff:08x}u', header)
header = re.sub(r'FingerprintHigh=0x[0-9a-f]+u', f'FingerprintHigh=0x{identity >> 32:08x}u', header)
header = re.sub(r'BuildId="[0-9a-f]+"', f'BuildId="{fingerprint[:16]}"', header)
output = struct.pack('<IIIIQ', MAGIC, 8192, height, len(records), identity)
output += b''.join(struct.pack('<IIIIffff', *r) for r in records)
output += encode_pixels(atlas.tobytes())
temporary = args.output / 'world-atlas.bin.tmp'
temporary.write_bytes(output)
temporary.replace(args.output / 'world-atlas.bin')
header_path.write_text(header, encoding='utf-8')
atlas.save(args.output / 'world-atlas.png')
manifest['fingerprint'] = fingerprint
manifest['sha256'].update(hashes)
(args.output / 'manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
print('BEAR_APPEARANCE_BAKE_COMPLETE', len(records), 'base sprites preserved:', len(base_records), flush=True)
