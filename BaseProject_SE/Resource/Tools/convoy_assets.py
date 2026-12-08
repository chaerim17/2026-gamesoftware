"""Convoy arrival props and synchronized mobility clips in the right-hand strip."""
import json
import math

def bake_convoy(context):
    bake, args = context['bake'], context['args']
    records, manifest = context['records'], context['manifest']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    first = len(records)
    names = []
    props = ['Departure_Muster_Markers', 'Convoy_Roadside_Rest', 'Temporary_Stay_Reception',
             'Arrival_Living_Layout', 'Arrival_Living_Layout_Prepared',
             'Travel_Stretcher', 'Travel_Stretcher_Occupied']
    anchors = json.loads((args.source / 'ConvoyArrival/npc_anchors.json').read_text(encoding='utf-8-sig'))
    collisions, spans, bounds, inspect = [], [], [], []
    for i, source in enumerate(props):
        name = 'ConvoyProp' + str(i)
        # Each static set has four directions in the new right-hand strip.
        slot = i * 4
        bake(name, source, lambda n: True, 1, [(None, 0)], [j * math.pi / 2 for j in range(4)],
             fixed_origin=[0, 0, 0], tile_origin=(6144, 640 + i * 128),
             tile_columns=4)
        names.append(name)
        item = manifest['assets'][name]
        bounds.append([item['bounds'][0][0], item['bounds'][0][2], item['bounds'][1][0], item['bounds'][1][2]])
        key = source.removesuffix('_Prepared').removesuffix('_Occupied')
        point = next(a['position'] for a in anchors[key] if a['activity'] == 'entrance')
        inspect.append([point[0], -point[1]])
        asset = context['Glb'](source)
        start = len(collisions)
        for vertices, *_ in asset.geometry(lambda n: True, None, 0):
            lo, hi = vertices.min(axis=0), vertices.max(axis=0)
            if lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    actor_names = []
    actor_sets = [
        ('ConvoyTransportIdle', 'Stretcher_Transport_Idle', 'STRETCHER_Transport_Idle', 2),
        ('ConvoyTransportWalk', 'Stretcher_Transport_Walk', 'STRETCHER_Transport_Walk', 4),
        ('ConvoyElderIdle', 'Refugee_Elder_Travel', 'ELDER_Rest_Idle', 2),
        ('ConvoyElderWalk', 'Refugee_Elder_Travel', 'ELDER_Slow_Walk', 4),
        ('ConvoyInjuredIdle', 'Refugee_Injured_Travel', 'SURV_Injured_Idle', 2),
        ('ConvoyInjuredWalk', 'Refugee_Injured_Travel', 'SURV_Injured_Limp', 4)]
    row = 1536
    for name, source, clip, count in actor_sets:
        bake(name, source, lambda n: True, 1, [(clip, i / count) for i in range(count)],
             [j * math.pi / 2 for j in range(4)], fixed_origin=[0, 0, 0],
             tile_origin=(6144, row), tile_columns=4)
        actor_names.append(name)
        row += count * 128
    header = '#pragma once\nnamespace ConvoyResources\n{\n'
    header += 'constexpr unsigned ActorFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in actor_names) + '};\n'
    header += 'constexpr float ActorScales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in actor_names) + '};\n'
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
    (args.output / 'ConvoyLayout.h').write_text(header, encoding='utf-8')
    manifest['convoy'] = {'first': first, 'assets': names + actor_names, 'origin': [6144, 640]}
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
