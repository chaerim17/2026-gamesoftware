"""Convert village density props, keeping previous sprite IDs, pixels and metadata.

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
from village_density_assets import bake_village_density

parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
tool = Path(__file__).with_name('bake_resources.py')
manifest = json.loads((args.output / 'manifest.json').read_text(encoding='utf-8'))
if 'fortress_rewards' not in manifest:
    raise ValueError('Fortress reward base extension required; use full bake first')
if 'trade_route' in manifest:
    raise ValueError('Trade-route extension present; use the full baker or latest trade converter')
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
if 'village_density' in manifest:
    records = records[:manifest['village_density']['first']]
    for name in manifest['village_density']['assets']:
        manifest['assets'].pop(name, None)
# Clear only the previous leader extension when rebaking; the helper finds free tiles.
if 'village_density' in manifest:
    for x,y in manifest['village_density']['tiles']:
        atlas.paste((0,0,0,0),(x,y,x+128,y+128))
namespace = dict(args=args, np=np, Image=Image, io=io, json=json, math=math,
                 struct=struct, Path=Path, hashlib=hashlib, SIZE=192, SS=2,
                 ANCHOR=np.array([96, 144]) * 2, records=records, atlas=atlas,
                 manifest=manifest, ATLAS_W=8192, ATLAS_H=height)
tree = ast.parse(tool.read_text(encoding='utf-8-sig'))
definitions = ast.Module(body=[n for n in tree.body if isinstance(n, (ast.FunctionDef, ast.ClassDef))], type_ignores=[])
exec(compile(definitions, str(tool), 'exec'), namespace)
base_records = list(records)
bake_village_density(namespace)
if records[:len(base_records)] != base_records:
    raise ValueError('Base sprite metadata changed')
if not all(r[0] + r[2] <= 8192 and r[1] + r[3] <= height for r in records):
    raise ValueError('Patrol prop atlas overflow')
sources = [p for folder in ('VillageDensity',) for p in (args.source / folder).rglob('*') if p.suffix in ('.glb', '.json', '.csv')]
hashes = {str(p.relative_to(args.source)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sources}
base_fingerprint = manifest.get('village_density_base_fingerprint', manifest['fingerprint'])
manifest['village_density_base_fingerprint'] = base_fingerprint
fingerprint = hashlib.sha256((base_fingerprint + json.dumps(hashes, sort_keys=True) +
                             tool.read_text(encoding='utf-8-sig') +
                             Path(__file__).read_text(encoding='utf-8') +
                             Path(__file__).with_name('village_density_assets.py').read_text(encoding='utf-8')).encode()).hexdigest()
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
print('VILLAGE_DENSITY_BAKE_COMPLETE', len(records), 'base sprites preserved:', len(base_records), flush=True)
