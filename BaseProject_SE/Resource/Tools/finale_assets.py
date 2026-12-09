"""Settlement finale props, fire loops and synchronized ember transfer actions."""
import json
import math

def bake_finale(context):
    bake, args = context['bake'], context['args']
    records, manifest = context['records'], context['manifest']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    first = len(records)
    names = []
    props = ['New_Common_Hearth', 'Ember_Transfer_Tools', 'Settlement_Pledge_Records',
             'Life_Begins_Props', 'Fireside_Common_Seats', 'New_Common_Hearth_Prepared',
             'Settlement_Pledge_Records_Prepared', 'Life_Begins_Props_Prepared']
    metadata = json.loads((args.source / 'SettlementFire/preparation_manifest.json').read_text(encoding='utf-8-sig'))
    anchors = {a['id']: a['markers'] for a in metadata}
    collisions, spans, bounds, inspect = [], [], [], []
    for i, source in enumerate(props):
        name = 'FinaleProp' + str(i)
        # Each static set has four directions in the new right-hand strip.
        slot = i * 4
        bake(name, source, lambda n: True, 1, [(None, 0)], [j * math.pi / 2 for j in range(4)],
             fixed_origin=[0, 0, 0], tile_origin=(6144, 3840 + i * 128),
             tile_columns=4)
        names.append(name)
        item = manifest['assets'][name]
        bounds.append([item['bounds'][0][0], item['bounds'][0][2], item['bounds'][1][0], item['bounds'][1][2]])
        key = source.removesuffix('_Prepared')
        point = next(a['position'] for a in anchors[key] if a['activity'] == ('entrance' if i in (0, 5) else 'handoff'))
        inspect.append([point[0], -point[1]])
        asset = context['Glb'](source)
        start = len(collisions)
        for vertices, *_ in asset.geometry(lambda n: True, None, 0):
            lo, hi = vertices.min(axis=0), vertices.max(axis=0)
            if lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    extra = []
    for index, state in enumerate(['Embers', 'Catching', 'Steady']):
        name = 'FinaleFire' + str(index)
        bake(name, 'New_Common_Hearth_' + state, lambda n: True, 1,
             [('New_Common_Hearth_' + state + '_Loop', f / 3) for f in range(3)],
             [j * math.pi / 2 for j in range(4)], fixed_origin=[0, 0, 0],
             tile_origin=(6144, 4864 + index * 384), tile_columns=4)
        extra.append(name)
    for index, (source, clip, count, row) in enumerate([
            ('Ember_Keeper_Interaction', 'EMBER_Transfer', 12, 6016),
            ('Ember_Keeper_Tend', 'EMBER_Tend', 4, 7552)]):
        asset = context['Glb'](source)
        excluded = set()
        def descend(node):
            excluded.add(asset.g['nodes'][node].get('name', ''))
            for child in asset.g['nodes'][node].get('children', []):
                descend(child)
        descend(next(i for i, node in enumerate(asset.g['nodes']) if node.get('name') == 'New_Common_Hearth_Root'))
        name = 'FinaleAction' + str(index)
        times = ([0, 1.8, 2.9, 3.5, 4, 4.5, 4.833333333333333, 5.3, 6.2, 7, 7.833333333333333, 8]
                 if index == 0 else [0, 1, 1.5, 3])
        bake(name, source, lambda n: n not in excluded, 1,
             [(clip, time / (8 if index == 0 else 3)) for time in times],
             [j * math.pi / 2 for j in range(4)], fixed_origin=[0, 0, 0],
             tile_origin=(6144, row), tile_columns=4)
        extra.append(name)
    header = '#pragma once\nnamespace FinaleResources\n{\n'
    header += 'constexpr unsigned ExtraFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in extra) + '};\n'
    header += 'constexpr float ExtraScales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in extra) + '};\n'
    header += 'constexpr float TransferSeconds=8.f, PlaceSeconds=4.833333333f, TendSeconds=3.f;\n'
    header += 'constexpr float TransferTimes[]={0.f,1.8f,2.9f,3.5f,4.f,4.5f,4.833333333f,5.3f,6.2f,7.f,7.833333333f,8.f}, TendTimes[]={0.f,1.f,1.5f,3.f};\n'
    header += 'constexpr unsigned PropFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in names) + '};\n'
    header += 'constexpr float PropScales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in names) + '};\n'
    header += 'struct Bounds {float left,top,right,bottom;};\nconstexpr Bounds PropBounds[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in b) + '}' for b in bounds) + '};\n'
    header += 'struct Point {float x,y;};\nconstexpr Point Inspect[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in p) + '}' for p in inspect) + '};\n'
    header += 'struct Collision {float x,y,hx,hy;};\nconstexpr Collision Collisions[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in b) + '}' for b in collisions) + '};\n'
    header += 'struct Span {unsigned first,count;};\nconstexpr Span Spans[]={'
    header += ','.join('{' + f'{s},{n}' + '}' for s, n in spans) + '};\n}\n'
    (args.output / 'FinaleLayout.h').write_text(header, encoding='utf-8')
    manifest['finale'] = {'first': first, 'assets': names + extra, 'origin': [6144, 3840]}
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
