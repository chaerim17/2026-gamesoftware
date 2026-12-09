"""Post-ending settled life props and quartermaster activity samples."""
import json
import math

def bake_settled(context):
    bake, args = context['bake'], context['args']
    records, manifest = context['records'], context['manifest']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    first = len(records)
    names = []
    props = ['Settled_Communal_Cooking', 'Settled_Shared_Worklife', 'Settled_Personal_Life',
             'Settled_Epilogue_Messages', 'Settled_Optional_Memorial',
             'Settled_Communal_Cooking_Prepared', 'Settled_Shared_Worklife_Prepared', 'Settled_Personal_Life_Prepared']
    metadata = json.loads((args.source / 'SettledLife/preparation_manifest.json').read_text(encoding='utf-8-sig'))
    anchors = {a['id']: a['markers'] for a in metadata}
    collisions, spans, bounds, inspect, work = [], [], [], [], []
    for i, source in enumerate(props):
        name = 'SettledProp' + str(i)
        # Each static set has four directions in the new right-hand strip.
        slot = i * 4
        bake(name, source, lambda n: True, 1, [(None, 0)], [j * math.pi / 2 for j in range(4)],
             fixed_origin=[0, 0, 0], tile_origin=(6656, i * 128),
             tile_columns=4)
        names.append(name)
        item = manifest['assets'][name]
        bounds.append([item['bounds'][0][0], item['bounds'][0][2], item['bounds'][1][0], item['bounds'][1][2]])
        key = source.removesuffix('_Prepared')
        point = next(a['position'] for a in anchors[key] if a['activity'] == 'handoff')
        inspect.append([point[0], -point[1]])
        marker = next(a['position'] for a in anchors[key] if a['activity'] == 'work')
        work.append([marker[0], -marker[1], marker[2]])
        asset = context['Glb'](source)
        start = len(collisions)
        for vertices, *_ in asset.geometry(lambda n: i not in (0, 5) or not any(k in n.lower() for k in ('bench', 'seat')), None, 0):
            lo, hi = vertices.min(axis=0), vertices.max(axis=0)
            if lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    extra = []
    times = [[0, 1, 1.5, 3], [0, .75, 1.5, 2.25], [0, .5, 1.5, 2.5], [0, 1, 1.2, 2]]
    for index, (source, clip) in enumerate([('Serve', 'LIFE_Serve'), ('Eat', 'LIFE_Eat'),
                                           ('Repair', 'LIFE_Repair'), ('Handoff', 'LIFE_Handoff')]):
        asset = context['Glb']('Settled_Activity_' + source)
        chosen = set()
        def descend(node):
            chosen.add(asset.g['nodes'][node].get('name', ''))
            for child in asset.g['nodes'][node].get('children', []):
                descend(child)
        for i, node in enumerate(asset.g['nodes']):
            name = node.get('name', '')
            if 'skin' in node or 'Rig' in name or name.startswith(('Left_Hand_', 'Right_Hand_', 'Two_Hand_', 'Repair_Tool_Head', 'Repair_Wood_Handle')):
                descend(i)
        name = 'SettledAction' + str(index)
        bake(name, 'Settled_Activity_' + source, lambda n: n in chosen, 1,
             [(clip, t / (2 if index == 3 else 3)) for t in times[index]],
             [j * math.pi / 2 for j in range(4)], fixed_origin=[0, 0, 0],
             tile_origin=(6656, 1024 + index * 512), tile_columns=4)
        extra.append(name)
    sit = next(a['position'] for a in anchors['Settled_Communal_Cooking'] if a['activity'] == 'sit')
    header = '#pragma once\nnamespace SettledResources\n{\n'
    header += 'constexpr unsigned ActionFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in extra) + '};\n'
    header += 'constexpr float ActionScales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in extra) + '};\n'
    header += 'constexpr float Times[4][4]={{0.f,1.f,1.5f,3.f},{0.f,.75f,1.5f,2.25f},{0.f,.5f,1.5f,2.5f},{0.f,1.f,1.2f,2.f}};\n'
    header += 'constexpr unsigned PropFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in names) + '};\n'
    header += 'constexpr float PropScales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in names) + '};\n'
    header += 'struct Bounds {float left,top,right,bottom;};\nconstexpr Bounds PropBounds[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in b) + '}' for b in bounds) + '};\n'
    header += 'struct Point {float x,y;};\nconstexpr Point Inspect[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in p) + '}' for p in inspect) + '};\n'
    header += 'struct WorkPoint {float x,y,z;};\nconstexpr WorkPoint Work[]={' + ','.join('{' + ','.join(f'{float(v):.8f}f' for v in q) + '}' for q in work) + '};\n'
    header += 'constexpr WorkPoint EatRoot={' + ','.join(f'{float(v):.8f}f' for v in [sit[0], -sit[1]+.04, sit[2]-.485]) + '};\n'
    header += 'struct Collision {float x,y,hx,hy;};\nconstexpr Collision Collisions[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in b) + '}' for b in collisions) + '};\n'
    header += 'struct Span {unsigned first,count;};\nconstexpr Span Spans[]={'
    header += ','.join('{' + f'{s},{n}' + '}' for s, n in spans) + '};\n}\n'
    (args.output / 'SettledLayout.h').write_text(header, encoding='utf-8')
    manifest['settled'] = {'first': first, 'assets': names + extra, 'origin': [6656, 0]}
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
