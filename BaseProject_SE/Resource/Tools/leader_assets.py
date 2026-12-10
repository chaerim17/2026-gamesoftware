"""Bake authored leader clips and weapon markers without changing original GLBs."""
import json
import math


def bake_leader(c):
    args, manifest = c['args'], c['manifest']
    actor = json.loads((args.source/'BanditLeader/leader_manifest.json').read_text(encoding='utf-8-sig'))
    first = len(c['records'])
    tiles, names, ids, scales = [], [], [], []
    counts = [2, 3, 3, 3, 2, 4, 3, 5, 3, 3, 6, 4]
    c['SIZE'] = 128
    c['ANCHOR'] = c['np'].array([64, 96])*c['SS']

    def free_strip(count):
        for y in range(0, c['ATLAS_H']-127, 128):
            for x in range(0, c['ATLAS_W']-128*count+1, 128):
                if any(x < rx+rw and x+128*count > rx and y < ry+rh and y+128 > ry
                       for rx, ry, rw, rh, *_ in c['records']):
                    continue
                tiles.extend((x+i*128, y) for i in range(count))
                return x, y
        raise ValueError('No free leader strip; existing sprites must be preserved')

    model = c['Glb']('Bandit_Leader')
    for direction, angle in enumerate([math.pi/4, -math.pi/4, 3*math.pi/4, 5*math.pi/4]):
        row, sizes = [], []
        for i, (clip, count) in enumerate(zip(actor['clips'], counts)):
            name = f'Leader{direction}Clip{i}'
            frames = [(clip['name'], j/(count if clip['loop'] else count-1)) for j in range(count)]
            c['bake'](name, 'Bandit_Leader', lambda n: True, 1, frames, [angle],
                      fixed_origin=[0, 0, 0], tile_origin=free_strip(count), tile_columns=count,
                      asset_override=model)
            names.append(name)
            row.append(manifest['assets'][name]['first'])
            sizes.append(manifest['assets'][name]['render_scale'])
        ids.append(row)
        scales.append(sizes)

    def floats(values):
        return ','.join(f'{v:.8f}f' for v in values)

    header = ['#pragma once', 'namespace LeaderResources', '{',
              'struct Clip {unsigned frames;float seconds;bool loop;float speed;};',
              'constexpr Clip Clips[]={'+','.join('{'+f"{n},{a['duration_seconds']:.8f}f,"+
                  str(a['loop']).lower()+f",{a['speed_mps']:.8f}f"+'}' for a,n in zip(actor['clips'],counts))+'};',
              'constexpr unsigned First[4][12]={'+','.join('{'+','.join(map(str,row))+'}' for row in ids)+'};',
              'constexpr float Scales[4][12]={'+','.join('{'+floats(row)+'}' for row in scales)+'};',
              'struct Blade {float ax,ay,bx,by;};']
    nodes = {n.get('name'):i for i,n in enumerate(model.g['nodes'])}
    for index, label in [(7,'Slash'), (10,'Slam')]:
        clip = actor['clips'][index]
        count = clip['frames'][1]-clip['frames'][0]+1
        blade = []
        for j in range(count):
            model.geometry(lambda n: True, clip['name'], j/(count-1))
            pair = []
            for name in ['Weapon_Hit_Start', 'Weapon_Hit_End']:
                point = model.worlds[nodes[name]][:3,3]
                pair.extend([point[0],point[2]])
            blade.append(pair)
        header.append('constexpr Blade '+label+'[]={'+','.join('{'+floats(v)+'}' for v in blade)+'};')
        for event, suffix in [('Hit_Window_Open','Open'),('Hit_Window_Close','Close')]:
            frame = next(e['frame'] for e in clip['events'] if e['name']==event)
            header.append(f'constexpr float {label}{suffix}={(frame-1)/actor["fps"]:.8f}f;')
    body = actor['body_collision'];x,y,_=body['center'];w,d,_=body['dimensions']
    header += ['struct BodyBox {float x,y,hx,hy;};',
               'constexpr BodyBox Body={'+floats([x,-y,w/2,d/2])+'};','}']
    (args.output/'LeaderLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['leader']={'first':first,'assets':names,'tiles':tiles}
    c['SIZE']=192
    c['ANCHOR']=c['np'].array([96,144])*c['SS']
