"""Individual outskirts modules, collision meshes, sockets and walkable triangles."""
import json
import math


def bake_outskirts(c):
    args, manifest, np = c['args'], c['manifest'], c['np']
    catalog = json.loads((args.source/'VillageOutskirts/parts_catalog.json').read_text(encoding='utf-8-sig'))
    first = len(c['records'])
    names, tiles, ids, scales, boxes, spans, triangles, walks, bounds, markers = [], [], [], [], [], [], [], [], [], []
    c['SIZE'] = 128
    c['ANCHOR'] = np.array([64, 96])*c['SS']

    def tile():
        for y in range(0, c['ATLAS_H']-127, 128):
            for x in range(0, c['ATLAS_W']-127, 128):
                if any(x < rx+rw and x+128 > rx and y < ry+rh and y+128 > ry for rx, ry, rw, rh, *_ in c['records']):
                    continue
                tiles.append((x, y, 128, 128))
                return x, y
        raise ValueError('No free outskirts tile; preserve base cache')

    def geometry(file):
        model = c['Glb'](file.split('/')[-1][:-4])
        return model.geometry(lambda n: True, None, 0)

    parts = [p for group in catalog['sets'] for p in group['parts']]
    for index, part in enumerate(parts):
        source = part['name']
        frames, fits = [], []
        for direction in range(4):
            name = f'Outskirts{index}Direction{direction}'
            names.append(name)
            c['bake'](name, source, lambda n: True, 1, [(None, 0)], [math.pi+direction*math.pi/2], fixed_origin=[0, 0, 0], tile_origin=tile(), tile_columns=1)
            frames.append(manifest['assets'][name]['first'])
            fits.append(manifest['assets'][name]['render_scale'])
        ids.append(frames)
        scales.append(fits)
        lo, hi = part['bounds_local']
        bounds.append([-hi[0], lo[1], -lo[0], hi[1]])
        start = len(boxes)
        if part['collision_file']:
            for v, *_ in geometry(part['collision_file']):
                a, b = v.min(axis=0), v.max(axis=0)
                boxes.append([-(a[0]+b[0])/2, -(a[2]+b[2])/2, (b[0]-a[0])/2, (b[2]-a[2])/2])
        spans.append([start, len(boxes)-start])
        start = len(triangles)
        if part['walkable_file']:
            for v, uv, faces, *_ in geometry(part['walkable_file']):
                for face in faces:
                    row = [[-v[i][0], -v[i][2], v[i][1]] for i in face]
                    area = (row[1][0]-row[0][0])*(row[2][1]-row[0][1])-(row[1][1]-row[0][1])*(row[2][0]-row[0][0])
                    if abs(area) > 1e-7:
                        triangles.append([v for point in row for v in point])
        walks.append([start, len(triangles)-start])
        for name, point in part['anchors'].items():
            markers.append([index, name, -point[0], point[1], point[2]])

    def f(row):
        return ','.join(f'{float(v):.8f}f' for v in row)
    def rows(data, convert):
        return ','.join('{'+convert(row)+'}' for row in data)
    header = ['#pragma once', 'namespace OutskirtsResources {',
              'enum Asset {'+','.join(p['name'] for p in parts)+',AssetCount};',
              'struct Box {float x,y,hx,hy;}; struct Span {unsigned first,count;};',
              'struct Triangle {float ax,ay,az,bx,by,bz,cx,cy,cz;};',
              'struct Bounds {float minX,minY,maxX,maxY;};',
              'struct Marker {int asset; const char* name; float x,y,z;};',
              'constexpr unsigned First[][4]={'+rows(ids, lambda r: ','.join(map(str,r)))+'};',
              'constexpr float Scales[][4]={'+rows(scales,f)+'};',
              'constexpr Box Boxes[]={'+rows(boxes,f)+'};',
              'constexpr Span Spans[]={'+rows(spans,lambda r: ','.join(map(str,r)))+'};',
              'constexpr Triangle Walks[]={'+rows(triangles,f)+'};',
              'constexpr Span WalkSpans[]={'+rows(walks,lambda r: ','.join(map(str,r)))+'};',
              'constexpr Bounds BoundsTable[]={'+rows(bounds,f)+'};',
              'constexpr Marker Markers[]={'+','.join('{'+str(a)+','+json.dumps(n)+','+f([x,y,z])+'}' for a,n,x,y,z in markers)+'};', '}']
    (args.output/'OutskirtsLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['outskirts'] = {'first':first, 'assets':names, 'tiles':tiles}
    c['SIZE'] = 192
    c['ANCHOR'] = np.array([96,144])*c['SS']
