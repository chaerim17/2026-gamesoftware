"""Static border post props; Blender +Y becomes game +Y through a half turn."""
import json
import math


def bake_border_post(c):
    args, manifest = c['args'], c['manifest']
    metadata = json.loads((args.source/'RuinedBorderPost/asset_manifest.json').read_text(encoding='utf-8-sig'))
    layout = json.loads((args.source/'RuinedBorderPost/site_layout.json').read_text(encoding='utf-8-sig'))
    first = len(c['records'])
    c['SIZE'] = 256
    c['ANCHOR'] = c['np'].array([128,192])*c['SS']
    names, offsets, markers, spans, boxes = [], [], [], [], []
    for i, item in enumerate(metadata):
        name = 'BorderPost'+str(i)
        # glTF (x,-BlenderY) rotated by pi gives game (-BlenderX,+BlenderY).
        c['bake'](name,item['id'],lambda n:True,1,[(None,0)],[math.pi],
                  fixed_origin=[0,0,0],tile_origin=(6656,4480+i*256),tile_columns=1)
        names.append(name)
        px,py,_=item['placement']
        offsets.append([-px,py])
        inspect=next(m['position'] for m in item['markers'] if m['activity']=='inspect')
        markers.append([-inspect[0],inspect[1]])
        start=len(boxes)
        for box in item['colliders']:
            x,y,z=box['center'];w,d,h=box['dimensions']
            if z-h/2<1.6 and z+h/2>.15:
                boxes.append([-x,y,w/2,d/2,box['yaw']+math.pi])
        spans.append([start,len(boxes)-start])
        lo,hi=item['local_bounds']
        assert lo[0]+px>=layout['site_bounds']['x'][0]-.05
        assert hi[0]+px<=layout['site_bounds']['x'][1]+.05
        assert lo[1]+py>=layout['site_bounds']['y'][0]-.05
        assert hi[1]+py<=layout['site_bounds']['y'][1]+.05
    def floats(values): return ','.join(f'{float(v):.8f}f' for v in values)
    header=['#pragma once','namespace BorderPostResources','{',
            'struct Point {float x,y;};',
            'constexpr Point Offsets[]={'+','.join('{'+floats(v)+'}' for v in offsets)+'};',
            'constexpr Point Inspect[]={'+','.join('{'+floats(v)+'}' for v in markers)+'};',
            'struct Box {float x,y,hx,hy,angle;};',
            'constexpr Box Collisions[]={'+','.join('{'+floats(v)+'}' for v in boxes)+'};',
            'struct Span {unsigned first,count;};',
            'constexpr Span Spans[]={'+','.join('{'+','.join(map(str,v))+'}' for v in spans)+'};',
            'constexpr unsigned First[]={'+','.join(str(manifest['assets'][n]['first']) for n in names)+'};',
            'constexpr float Scales[]={'+','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in names)+'};']
    for name in ['Entrance_South','Exit_Inside']:
        p=next(m['position'] for m in metadata[0]['markers'] if m['name']==name)
        header.append('constexpr Point '+name+'={'+floats([-p[0],p[1]])+'};')
    header.append('}')
    (args.output/'BorderPostLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['border_post']={'first':first,'assets':names,'game_axis':'-BlenderX,+BlenderY'}
    c['SIZE']=192
    c['ANCHOR']=c['np'].array([96,144])*c['SS']
