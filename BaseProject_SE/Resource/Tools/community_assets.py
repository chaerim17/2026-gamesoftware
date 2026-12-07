"""Authored refugee community and trail/lakeshore assets in a separate atlas strip."""
import json
import math


def write_community_bounds(manifest, output):
    props = manifest['community']['assets'][9:]
    header = '#pragma once\nnamespace CommunityResources\n{\nstruct Bounds { float left,top,right,bottom; };\n'
    header += 'constexpr Bounds PropBounds[]={' + ','.join(
        '{' + ','.join(f'{v:.8f}f' for v in (
            manifest['assets'][name]['bounds'][0][0], manifest['assets'][name]['bounds'][0][2],
            manifest['assets'][name]['bounds'][1][0], manifest['assets'][name]['bounds'][1][2])) + '}'
        for name in props) + '};\n}\n'
    (output / 'CommunityBounds.h').write_text(header, encoding='utf-8')


def bake_community(context):
    bake, args = context['bake'], context['args']
    manifest, records = context['manifest'], context['records']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    row = 0
    first = len(records)
    names, actors, strides, seconds, direction_frames = [], [], [], [], []
    metadata = json.loads((args.source / 'RefugeeCommunity/characters_manifest.json').read_text(encoding='utf-8-sig'))
    for actor, item in enumerate(metadata):
        clips = item['clips']
        counts = [2, 4, 3, 4, 2]
        frames = [(clip['name'], i / (count if clip['loop'] else count - 1))
                  for clip, count in zip(clips, counts) for i in range(count)]
        name = 'CommunityActor' + str(actor)
        bake(name, item['id'], lambda n: True, 1, frames,
             [math.pi / 4, -math.pi / 4, 3 * math.pi / 4, 5 * math.pi / 4],
             fixed_origin=[0, 0, 0], tile_origin=(4608, row * 128), tile_columns=12)
        row += math.ceil(len(frames) * 4 / 12)
        names.append(name)
        actors.append(manifest['assets'][name]['first'])
        strides.append(clips[1]['duration_seconds'] * clips[1]['speed_mps'])
        seconds.append([c['duration_seconds'] for c in clips] + [4.0] * (7 - len(clips)))
        direction_frames.append(len(frames))
    rest_first = []
    for index, clip in enumerate(('REF_Rest_Seated', 'REF_Rest_Lying')):
        name = 'CommunityRestActor' + str(index)
        rest_first.append(len(records))
        bake(name, 'Refugee_Injured', lambda n: True, 1,
             [(clip, 0), (clip, .5)], [i * math.pi / 2 for i in range(4)],
             fixed_origin=[0, 0, 0], tile_origin=(4608, row * 128), tile_columns=12)
        row += 1
        names.append(name)
    props = [('CommunityVessel', 'Ember_Carry_Vessel', None),
             ('CommunityBaggage', 'Community_Refugee_Baggage', None),
             ('CommunityRest', 'Community_Temporary_Rest', None),
             ('CommunityEmblems', 'Community_Cloth_Emblems', None),
             ('TrailAttackedCamp', 'Attacked_Campsite', None),
             ('TrailFootprints', 'Pursuit_Clue_Kit', ['Mud_Footprint_' + str(i) for i in range(6)]),
             ('TrailSnaggedCloth', 'Pursuit_Clue_Kit', ['Snagged_Branch', 'Snagged_Torn_Cloth']),
             ('TrailDraggedLoad', 'Pursuit_Clue_Kit', ['Dragged_Load_Scrape', 'Dislodged_Mud_Clods'])]
    props += [('Shore' + str(i), 'Lakeshore_Prop_Kit', [module]) for i, module in enumerate(
        ['Reeds_Small', 'Reeds_Dense', 'Driftwood_Branched', 'Driftwood_Small',
         'Wet_Shore_Stone_0', 'Wet_Shore_Stone_1', 'Wet_Shore_Stone_2'])]
    collisions, spans, prop_frames = [], [], []
    for prop, (name, source, modules) in enumerate(props):
        frames = 8 if 5 <= prop <= 7 else 4
        bake(name, source, lambda n: True, 1, [(None, 0)],
             [i * math.pi * 2 / frames for i in range(frames)], modules=modules,
             fixed_origin=None if modules else [0, 0, 0],
             tile_origin=(4608, row * 128), tile_columns=12)
        row += 1
        names.append(name)
        prop_frames.append(frames)
        # Same descendant selection and origin as the rendered asset.
        asset = context['Glb'](source)
        chosen = set()
        def descend(index):
            chosen.add(asset.g['nodes'][index].get('name', ''))
            for child in asset.g['nodes'][index].get('children', []):
                descend(child)
        if modules:
            for index, node in enumerate(asset.g['nodes']):
                if node.get('name') in modules:
                    descend(index)
        origin = context['np'].array(manifest['assets'][name]['origin'])
        start = len(collisions)
        for vertices, *_ in asset.geometry(lambda n: not modules or n in chosen, None, 0):
            lo, hi = vertices.min(axis=0) - origin, vertices.max(axis=0) - origin
            # Reed, shallow clues and soft sleeping mats are walkable scenery.
            if prop not in (2, 5, 6, 7, 8, 9) and lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    if row * 128 > context['ATLAS_H']:
        raise ValueError('Community atlas strip overflow')
    header = '#pragma once\nnamespace CommunityResources\n{\n'
    header += 'constexpr unsigned ActorFirst[]={' + ','.join(map(str, actors)) + '};\n'
    header += 'constexpr unsigned DirectionFrames[]={' + ','.join(map(str, direction_frames)) + '};\n'
    header += 'constexpr unsigned ClipFirst[]={0,2,6,9,13,15,17}, ClipFrames[]={2,4,3,4,2,2,2};\n'
    header += 'constexpr float ClipSeconds[7][7]={' + ','.join(
        '{' + ','.join(f'{v:.8f}f' for v in durations) + '}' for durations in seconds) + '};\n'
    header += 'constexpr float WalkStride[]={' + ','.join(f'{v:.8f}f' for v in strides) + '};\n'
    header += 'constexpr unsigned RestFirst[]={' + ','.join(map(str, rest_first)) + '};\n'
    header += 'constexpr float RestScales[]={' + ','.join(
        f"{manifest['assets'][n]['render_scale']:.8f}f" for n in names[7:9]) + '};\n'
    for label, entries in [('ActorScales', names[:7]), ('PropScales', names[9:])]:
        header += 'constexpr float ' + label + '[]={' + ','.join(
            f"{manifest['assets'][name]['render_scale']:.8f}f" for name in entries) + '};\n'
    header += 'constexpr unsigned PropFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in names[9:]) + '};\n'
    header += 'constexpr unsigned PropFrames[]={' + ','.join(map(str, prop_frames)) + '};\n'
    header += 'struct Collision { float x,y,hx,hy; };\nconstexpr Collision Collisions[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in box) + '}' for box in collisions) + '};\n'
    header += 'struct Span { unsigned first,count; };\nconstexpr Span Spans[]={'
    header += ','.join('{' + f'{start},{count}' + '}' for start, count in spans) + '};\n'
    anchors = json.loads((args.source / 'RefugeeCommunity/npc_anchors.json').read_text(encoding='utf-8-sig'))
    for marker in anchors['Community_Temporary_Rest']:
        if marker['name'] in ('Rest_Seated', 'Rest_Lying'):
            x, y, z = marker['position']
            name = 'RestSeated' if marker['name'] == 'Rest_Seated' else 'RestLying'
            header += f'constexpr float {name}X={x:.8f}f, {name}Y={-y:.8f}f, {name}Height={z * 40:.8f}f;\n'
    header += '}\n'
    (args.output / 'CommunityLayout.h').write_text(header, encoding='utf-8')
    manifest['community'] = {'first': first, 'assets': names, 'strip_x': 4608, 'tile_size': 128}
    write_community_bounds(manifest, args.output)
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
