"""Settlement investigation extension in the unused bottom of the community strip."""
import json
import math


def bake_survey(context):
    bake, args = context['bake'], context['args']
    records, manifest = context['records'], context['manifest']
    context['SIZE'] = 128
    context['ANCHOR'] = context['np'].array([64, 96]) * context['SS']
    first = len(records)
    names = []
    clips = [('COMM_Idle', 2, 2.0, True), ('COMM_Walk', 4, 1.0, True),
             ('COMM_Talk', 3, 2.4, False), ('SURVEY_Inspect_Water', 4, 3.0, False),
             ('SURVEY_Tend_Field', 4, 4.0, False), ('SURVEY_Point_Location', 3, 2.4, False)]
    frames = [(clip, i / (count if loop else count - 1))
              for clip, count, _, loop in clips for i in range(count)]
    bake('SurveyResident', 'Settlement_Survey_Resident', lambda n: True, 1, frames,
         [i * math.pi / 2 for i in range(4)], fixed_origin=[0, 0, 0],
         tile_origin=(4608, 6656), tile_columns=12)
    names.append('SurveyResident')
    props = ['Water_Source_Survey_Kit', 'Cultivation_Survey_Kit', 'Housing_Occupancy_Kit',
             'Settlement_Proposal_Records', 'Alternative_Settlement_Workyard']
    markers = ['Entrance_Water', 'Entrance_Fields', 'Entrance_Housing',
               'Inspect_SettlementRecords', 'Handoff_NewArrivals']
    anchors = json.loads((args.source / 'SettlementSurvey/npc_anchors.json').read_text(encoding='utf-8-sig'))
    collisions, spans, bounds, inspect = [], [], [], []
    for i, source in enumerate(props):
        name = 'SurveyProp' + str(i)
        # Actor uses seven rows; the four-direction props share the next two rows.
        slot = i * 4
        bake(name, source, lambda n: True, 1, [(None, 0)], [j * math.pi / 2 for j in range(4)],
             fixed_origin=[0, 0, 0], tile_origin=(4608 + slot % 12 * 128, 7552 + slot // 12 * 128),
             tile_columns=4)
        names.append(name)
        item = manifest['assets'][name]
        bounds.append([item['bounds'][0][0], item['bounds'][0][2], item['bounds'][1][0], item['bounds'][1][2]])
        point = next(a['position'] for a in anchors[source] if a['name'] == markers[i])
        inspect.append([point[0], -point[1]])
        asset = context['Glb'](source)
        start = len(collisions)
        for vertices, *_ in asset.geometry(lambda n: True, None, 0):
            lo, hi = vertices.min(axis=0), vertices.max(axis=0)
            if lo[1] < .65 and hi[1] > .18:
                collisions.append([(lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2,
                                   (hi[0] - lo[0]) / 2, (hi[2] - lo[2]) / 2])
        spans.append((start, len(collisions) - start))
    header = '#pragma once\nnamespace SurveyResources\n{\n'
    header += 'constexpr unsigned Resident=' + str(manifest['assets'][names[0]]['first']) + ';\n'
    header += f"constexpr float ResidentScale={manifest['assets'][names[0]]['render_scale']:.8f}f;\n"
    header += 'constexpr unsigned ClipFirst[]={0,2,6,9,13,17}, ClipFrames[]={2,4,3,4,4,3};\n'
    header += 'constexpr float ClipSeconds[]={2.f,1.f,2.4f,3.f,4.f,2.4f}, WalkStride=.6667f;\n'
    header += 'constexpr unsigned PropFirst[]={' + ','.join(str(manifest['assets'][n]['first']) for n in names[1:]) + '};\n'
    header += 'constexpr float PropScales[]={' + ','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in names[1:]) + '};\n'
    header += 'struct Bounds {float left,top,right,bottom;};\nconstexpr Bounds PropBounds[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in b) + '}' for b in bounds) + '};\n'
    header += 'struct Point {float x,y;};\nconstexpr Point Inspect[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in p) + '}' for p in inspect) + '};\n'
    header += 'struct Collision {float x,y,hx,hy;};\nconstexpr Collision Collisions[]={'
    header += ','.join('{' + ','.join(f'{float(v):.8f}f' for v in b) + '}' for b in collisions) + '};\n'
    header += 'struct Span {unsigned first,count;};\nconstexpr Span Spans[]={'
    header += ','.join('{' + f'{s},{n}' + '}' for s, n in spans) + '};\n}\n'
    (args.output / 'SurveyLayout.h').write_text(header, encoding='utf-8')
    manifest['survey'] = {'first': first, 'assets': names, 'origin': [4608, 6656]}
    context['SIZE'] = 192
    context['ANCHOR'] = context['np'].array([96, 144]) * context['SS']
