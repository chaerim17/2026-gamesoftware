"""Wildlife species, habitat props and a cutaway cave without changing old sprite IDs."""
import json
import math


def bake_wildlife(c):
    from bear_appearance_assets import natural_bear
    bake, args, manifest, records = c['bake'], c['args'], c['manifest'], c['records']
    c['SIZE'] = 128
    c['ANCHOR'] = c['np'].array([64, 96]) * c['SS']
    first = len(records)
    native = json.loads((args.source / 'WildlifeCave/wildlife_manifest.json').read_text(encoding='utf-8-sig'))
    deer = json.loads((args.source / 'WildlifeCave/deer_manifest.json').read_text(encoding='utf-8-sig'))
    creatures = [deer] + native
    sources = ['Forest_Deer_Expanded', 'Wild_Boar', 'Wild_Bear', 'Bear_Boss']
    suffixes = [
        ['Idle', 'Walk', 'Run', 'Alert', 'Hit', 'Death', 'Graze'],
        ['Idle', 'Walk', 'Run', 'Warning', 'Hit', 'Death', 'Charge_Prepare', 'Charge', 'Charge_Recover', 'Forage', 'Sniff'],
        ['Idle', 'Walk', 'Run', 'Warning', 'Hit', 'Death', 'Swipe_Prepare', 'Swipe_Strike', 'Swipe_Recover', 'Rear', 'Rest'],
        ['Idle', 'Walk', 'Run', 'Warning', 'Hit', 'Death', 'Swipe_Prepare', 'Swipe_Strike', 'Swipe_Recover', 'Roar',
         'Charge_Prepare', 'Charge', 'Charge_Recover', 'Slam_Prepare', 'Slam_Strike', 'Slam_Recover']]
    counts = [[2,3,3,2,2,4,2], [2,3,3,2,2,4,2,3,2,2,2],
              [2,3,3,2,2,4,2,4,2,2,2], [2,3,3,2,2,4,2,4,2,2,2,3,2,3,4,3]]
    names, rows, cursor = [], [], 0
    for kind, (source, suffix, samples, meta) in enumerate(zip(sources, suffixes, counts, creatures)):
        clips = []
        offset = 0
        descriptors = []
        for short, count in zip(suffix, samples):
            clip = ('CER_' if kind == 0 else source + '_') + short
            item = next(x for x in meta['clips'] if x['name'] == clip)
            seconds, loop, speed = item['duration_seconds'], item['loop'], item.get('speed_mps', 0)
            clips += [(clip, f / (count if loop else count - 1)) for f in range(count)]
            descriptors.append((offset, count, seconds, loop, speed))
            offset += count
        name = 'Wildlife' + str(kind)
        bake(name, source, lambda n: True, 1, clips, [j * math.pi/2 for j in range(4)],
             fixed_origin=[0,0,0], tile_origin=(7168,cursor), tile_columns=8, asset_override=natural_bear(c,source) if kind>=2 else None)
        cursor += math.ceil(offset * 4 / 8) * 128
        assert cursor <= 8192
        names.append(name)
        rows.append((offset, descriptors))
    cave = json.loads((args.source / 'WildlifeCave/cave_manifest.json').read_text(encoding='utf-8-sig'))
    metadata = {x['id']: x for x in cave}
    props = ['Bear_Cave_Entrance', 'Boar_Habitat_Traces', 'Bear_Habitat_Traces', 'Cave_Approach_Warnings',
             'Bear_Cave_Boss_Props', 'Bear_Cave_Reward_Cache', 'Bear_Cave_Reward_Cache_Prepared']
    bounds, spans, collisions = [], [], []
    for i, source in enumerate(props):
        name = 'WildProp' + str(i)
        bake(name, source, lambda n: True, 1, [(None,0)], [j * math.pi/2 for j in range(4)],
             fixed_origin=[0,0,0], tile_origin=(6656,3072+i*128), tile_columns=4)
        names.append(name)
        b = manifest['assets'][name]['bounds']
        bounds.append([b[0][0],b[0][2],b[1][0],b[1][2]])
        start = len(collisions)
        for box in metadata[source.removesuffix('_Prepared')].get('colliders', []):
            x,y,z = box['center']; w,d,h = box['dimensions']
            if 'Floor' not in box['name'] and z-h/2 < 1.6 and z+h/2 > .15:
                collisions.append([x,-y,w/2,d/2,box['yaw']])
        spans.append((start,len(collisions)-start))
    c['SIZE'] = 256
    c['ANCHOR'] = c['np'].array([128,192]) * c['SS']
    bake('WildCave', 'Bear_Cave_Encounter_Cutaway', lambda n: True, 1, [(None,0)], [0],
         fixed_origin=[0,0,0], tile_origin=(6656,4096), tile_columns=1)
    names.append('WildCave')
    floors, walls = [], []
    for box in metadata['Bear_Cave_Encounter']['colliders']:
        x,y,z = box['center']; w,d,h = box['dimensions']
        b = [x,-y,w/2,d/2,box['yaw']]
        if 'Floor' in box['name']:
            floors.append(b)
        elif z-h/2 < 1.6 and z+h/2 > .15:
            walls.append(b)
    markers = {x['name']:x['position'] for x in metadata['Bear_Cave_Encounter']['markers']}
    def floats(values): return ','.join(f'{float(v):.8f}f' for v in values)
    header = '#pragma once\nnamespace WildlifeResources\n{\n'
    header += 'constexpr unsigned First[]={' + ','.join(str(manifest['assets']['Wildlife'+str(i)]['first']) for i in range(4)) + '};\n'
    header += 'constexpr float Scales[]={' + ','.join(f"{manifest['assets']['Wildlife'+str(i)]['render_scale']:.8f}f" for i in range(4)) + '};\n'
    header += 'constexpr unsigned Stride[]={' + ','.join(str(r[0]) for r in rows) + '};\n'
    header += 'struct Clip {unsigned offset,frames; float seconds; bool loop; float speed;};\nconstexpr Clip Clips[4][16]={\n'
    for _, clips in rows:
        padded = clips + [clips[0]] * (16-len(clips))
        header += '{' + ','.join('{'+f'{o},{n},{sec:.8f}f,'+('true' if loop else 'false')+f',{speed:.8f}f'+'}' for o,n,sec,loop,speed in padded) + '},\n'
    header += '};\nstruct Box {float x,y,hx,hy,angle;};\n'
    for label, boxes in [('Collisions',collisions),('Floors',floors),('Walls',walls)]:
        header += 'constexpr Box '+label+'[]={' + ','.join('{'+floats(b)+'}' for b in boxes) + '};\n'
    bodies = []
    for meta in creatures:
        box = meta['body_collision']
        x,y,_ = box['center']; w,d,_ = box['dimensions']
        bodies.append([x,-y,w/2,d/2,0])
    header += 'constexpr Box Bodies[]={' + ','.join('{'+floats(b)+'}' for b in bodies) + '};\n'
    header += 'struct Bounds {float left,top,right,bottom;};\nconstexpr Bounds PropBounds[]={' + ','.join('{'+floats(b)+'}' for b in bounds)+'};\n'
    header += 'struct Span {unsigned first,count;};\nconstexpr Span Spans[]={' + ','.join('{'+f'{a},{b}'+'}' for a,b in spans) + '};\n'
    header += 'constexpr unsigned PropFirst[]={' + ','.join(str(manifest['assets']['WildProp'+str(i)]['first']) for i in range(7)) + '};\n'
    header += 'constexpr float PropScales[]={' + ','.join(f"{manifest['assets']['WildProp'+str(i)]['render_scale']:.8f}f" for i in range(7)) + '};\n'
    header += f"constexpr unsigned Cave={manifest['assets']['WildCave']['first']};\nconstexpr float CaveScale={manifest['assets']['WildCave']['render_scale']:.8f}f;\n"
    header += 'struct Point {float x,y;};\n'
    for name in ['Transition_Inside','Boss_Spawn','Reward_Position']:
        x,y,_=markers[name]
        header += 'constexpr Point '+name+'={'+floats([x,-y])+'};\n'
    header += '}\n'
    (args.output/'WildlifeLayout.h').write_text(header.replace('\n','\n'),encoding='utf-8')
    manifest['wildlife']={'first':first,'assets':names}
    c['SIZE']=192
    c['ANCHOR']=c['np'].array([96,144])*c['SS']
