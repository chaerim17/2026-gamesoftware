"""Departure preparation props appended after settlement survey frames."""
import json
import math

def bake_preparation(context):
    bake, args = context['bake'], context['args']
    records, manifest = context['records'], context['manifest']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    first = len(records)
    names = []
    props = ['Travel_Food_Supply_Set', 'Travel_Medical_Tools_Set', 'Luggage_Maintenance_Set',
             'Travel_Plan_Records_Set', 'Safe_Route_Verification_Set',
             'Travel_Food_Supply_Set_Prepared', 'Luggage_Maintenance_Set_Prepared']
    anchors = json.loads((args.source / 'DeparturePreparation/npc_anchors.json').read_text(encoding='utf-8-sig'))
    collisions, spans, bounds, inspect = [], [], [], []
    for i, source in enumerate(props):
        name = 'PreparationProp' + str(i)
        # Seven static sets use three rows after the survey extension.
        slot = i * 4
        bake(name, source, lambda n: True, 1, [(None, 0)], [j * math.pi / 2 for j in range(4)],
             fixed_origin=[0, 0, 0], tile_origin=(4608 + slot % 12 * 128, 7808 + slot // 12 * 128),
             tile_columns=4)
        names.append(name)
        item = manifest['assets'][name]
        bounds.append([item['bounds'][0][0], item['bounds'][0][2], item['bounds'][1][0], item['bounds'][1][2]])
        key = source.removesuffix('_Prepared')
        point = next(a['position'] for a in anchors[key] if a['activity'] == 'handoff')
        inspect.append([point[0], -point[1]])
        asset = context['Glb'](source)
        start = len(collisions)
        for vertices, *_ in asset.geometry(lambda n: True, None, 0):
            lo, hi = vertices.min(axis=0), vertices.max(axis=0)
            if lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    header = '#pragma once\nnamespace PreparationResources\n{\n'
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
    (args.output / 'PreparationLayout.h').write_text(header, encoding='utf-8')
    manifest['preparation'] = {'first': first, 'assets': names, 'origin': [4608, 7808]}
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
