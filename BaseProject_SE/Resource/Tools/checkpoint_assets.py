"""Append checkpoint assets in the right strip; preserve all existing atlas tiles."""
import json
import math


def bake_checkpoint(context):
    bake = context['bake']
    args = context['args']
    manifest = context['manifest']
    records = context['records']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    angles = [math.pi / 4, -math.pi / 4, 3 * math.pi / 4, 5 * math.pi / 4]
    clips = [('REM_Guard_Idle', 2), ('REM_Threaten', 3), ('REM_Negotiate', 2),
             ('REM_Allow_Passage', 4), ('REM_Passage_Idle', 2), ('REM_Return_To_Guard', 3)]
    frames = [(clip, i / (count if clip.endswith('Idle') else count - 1))
              for clip, count in clips for i in range(count)]
    first = len(records)
    assets = []
    cursor = 0
    for source in ('Remnant_Toll_Warrior', 'Remnant_Sentry'):
        name = 'Checkpoint' + ('Warrior' if source.endswith('Warrior') else 'Sentry')
        bake(name, source, lambda n: True, 1, frames, angles,
             fixed_origin=[0, 0, 0], tile_origin=(4096, cursor * 128), tile_columns=4)
        cursor += 16
        assets.append(name)
    props = [('CheckpointLeft', 'Road_Checkpoint_Barricade', 'Barricade_Left'),
             ('CheckpointRight', 'Road_Checkpoint_Barricade', 'Barricade_Right'),
             ('CheckpointCamp', 'Remnant_Camp_Props', 'Camp_'),
             ('CheckpointSign', 'Checkpoint_Warning_Signs', '')]
    collisions = []
    spans = []
    for name, source, prefix in props:
        asset = context['Glb'](source)
        chosen = set()
        def descend(index):
            chosen.add(asset.g['nodes'][index]['name'])
            for child in asset.g['nodes'][index].get('children', []):
                descend(child)
        for index, node in enumerate(asset.g['nodes']):
            if node.get('name', '').startswith(prefix):
                descend(index)
        select = lambda n, chosen=chosen: n in chosen
        bake(name, source, select, 1, [(None, 0)], [i * math.pi / 2 for i in range(4)],
             asset_override=asset, fixed_origin=[0, 0, 0],
             tile_origin=(4096, cursor * 128), tile_columns=4)
        cursor += 1
        assets.append(name)
        start = len(collisions)
        for vertices, *_ in asset.geometry(select, None, 0):
            lo, hi = vertices.min(axis=0), vertices.max(axis=0)
            if lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    meta = json.loads((args.source / 'Checkpoint/characters_manifest.json').read_text(encoding='utf-8-sig'))
    durations = [c['duration_seconds'] for c in meta[0]['clips']]
    header = '#pragma once\nnamespace CheckpointResources\n{\n'
    header += 'constexpr unsigned First[]={' + ','.join(str(manifest['assets'][n]['first']) for n in assets) + '};\n'
    header += 'constexpr float Scales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in assets) + '};\n'
    header += 'constexpr unsigned ClipFirst[]={0,2,5,7,11,13}, ClipFrames[]={2,3,2,4,2,3};\n'
    header += 'constexpr float ClipSeconds[]={' + ','.join(f'{v:.8f}f' for v in durations) + '};\n'
    header += 'constexpr float AllowEventSeconds=1.1f;\n'
    header += 'struct Collision { float x,y,hx,hy; };\nconstexpr Collision Collisions[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in row) + '}' for row in collisions) + '};\n'
    header += 'struct Span { unsigned first,count; };\nconstexpr Span Spans[]={'
    header += ','.join('{' + f'{start},{count}' + '}' for start, count in spans) + '};\n}\n'
    (args.output / 'CheckpointLayout.h').write_text(header, encoding='utf-8')
    manifest['checkpoint'] = {'first': first, 'assets': assets, 'tile_size': 128,
                              'right_strip_x': 4096, 'clip_durations': durations}
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
