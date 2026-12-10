"""Short patrol/bypass props with the same half-turn mapping as the border post."""
import json
import math


def bake_patrol_routes(c):
    args,manifest=c['args'],c['manifest']
    metadata=json.loads((args.source/'PatrolRouteProps/asset_manifest.json').read_text(encoding='utf-8-sig'))
    metadata=[next(item for item in metadata if item['id']==name) for name in
              ['Patrol_Trace_Cluster','Bypass_Entry_Clues','Small_Forest_Obstacles','Patrol_Pause_Props']]
    first=len(c['records']);names=[];spans=[];boxes=[];bounds=[]
    tiles=[(6656,7552),(6912,7552),(6912,7296),(6912,7424)]
    c['SIZE']=128;c['ANCHOR']=c['np'].array([64,96])*c['SS']
    for i,item in enumerate(metadata):
        name='PatrolProp'+str(i)
        c['bake'](name,item['id'],lambda n:True,1,[(None,0)],[math.pi,1.5*math.pi],
                  fixed_origin=[0,0,0],tile_origin=tiles[i],tile_columns=2)
        names.append(name)
        lo,hi=item['local_bounds'];bounds.append([-hi[0],lo[1],-lo[0],hi[1]])
        start=len(boxes)
        for box in item['colliders']:
            x,y,z=box['center'];w,d,h=box['dimensions']
            if z-h/2<1.6 and z+h/2>.15:boxes.append([-x,y,w/2,d/2,box['yaw']+math.pi])
        spans.append([start,len(boxes)-start])
    def floats(v):return ','.join(f'{float(x):.8f}f' for x in v)
    header=['#pragma once','namespace PatrolRouteResources','{',
            'struct Box {float x,y,hx,hy,angle;};',
            'constexpr Box Collisions[]={'+','.join('{'+floats(v)+'}' for v in boxes)+'};',
            'struct Span {unsigned first,count;};',
            'constexpr Span Spans[]={'+','.join('{'+','.join(map(str,v))+'}' for v in spans)+'};',
            'struct Bounds {float left,top,right,bottom;};',
            'constexpr Bounds Footprints[]={'+','.join('{'+floats(v)+'}' for v in bounds)+'};',
            'constexpr unsigned First[]={'+','.join(str(manifest['assets'][n]['first']) for n in names)+'};',
            'constexpr float Scales[]={'+','.join(f"{manifest['assets'][n]['render_scale']:.8f}f" for n in names)+'};',
            'struct Point {float x,y;};']
    for name in ['Clearance_Left','Clearance_Right']:
        p=next(m['position'] for m in metadata[2]['markers'] if m['name']==name)
        header.append('constexpr Point '+name+'={'+floats([-p[0],p[1]])+'};')
    header.append('}')
    (args.output/'PatrolRouteLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['patrol_route']={'first':first,'assets':names}
    c['SIZE']=192;c['ANCHOR']=c['np'].array([96,144])*c['SS']
