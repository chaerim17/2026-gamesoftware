"""Bandit camp environment, humanoid clips and authored blade sample conversion."""
import json
import math


def bake_bandit_camp(c):
    args,manifest=c['args'],c['manifest']
    folder=args.source/'BanditCamp'
    props=json.loads((folder/'asset_manifest.json').read_text(encoding='utf-8-sig'))
    layout=json.loads((folder/'site_layout.json').read_text(encoding='utf-8-sig'))
    actor=json.loads((folder/'bandit_manifest.json').read_text(encoding='utf-8-sig'))
    first=len(c['records'])
    names,offsets,boxes,spans=[],[],[],[]
    c['SIZE']=256;c['ANCHOR']=c['np'].array([128,192])*c['SS']
    for i,item in enumerate(props):
        name='BanditCamp'+str(i)
        tile=(6912,4480+i*256) if i<5 else (6656,7296)
        c['bake'](name,item['id'],lambda n:True,1,[(None,0)],[math.pi],fixed_origin=[0,0,0],tile_origin=tile,tile_columns=1)
        names.append(name)
        px,py,_=item['placement'];offsets.append([-px,py])
        start=len(boxes)
        for box in item['colliders']:
            x,y,z=box['center'];w,d,h=box['dimensions']
            if z-h/2<1.6 and z+h/2>.15:boxes.append([-x,y,w/2,d/2,box['yaw']+math.pi])
        spans.append([start,len(boxes)-start])
    samples=[2,3,3,2,2,4,2,2,4]
    clips,descriptors=[],[];offset=0
    for clip,count in zip(actor['clips'],samples):
        clips.extend((clip['name'],i/(count if clip['loop'] else count-1)) for i in range(count))
        descriptors.append([offset,count,clip['duration_seconds'],clip['loop'],clip['speed_mps']]);offset+=count
    assert offset==24
    c['SIZE']=128;c['ANCHOR']=c['np'].array([64,96])*c['SS']
    # Two lower directions fit the left strip; the other two fit below all wildlife frames.
    for name,angles,tile,columns in [('BanditActorFront',[math.pi/4,-math.pi/4],(6656,5760),4),
                                    ('BanditActorBack',[3*math.pi/4,5*math.pi/4],(6656,7680),12)]:
        c['bake'](name,'Common_Bandit',lambda n:True,1,clips,angles,fixed_origin=[0,0,0],tile_origin=tile,tile_columns=columns)
        names.append(name)
    # Keep animation-derived hand/weapon markers; this is asset conversion, not game execution.
    mesh=c['Glb']('Common_Bandit')
    nodes={n.get('name'):i for i,n in enumerate(mesh.g['nodes'])}
    blade=[]
    for i in range(13):
        mesh.geometry(lambda n:True,'BANDIT_Attack_Strike',i/12)
        pair=[]
        for name in ['Weapon_Hit_Start','Weapon_Hit_End']:
            p=mesh.worlds[nodes[name]][:3,3];pair.extend([p[0],p[2]])
        blade.append(pair)
    def floats(v):return ','.join(f'{float(x):.8f}f' for x in v)
    header=['#pragma once','namespace BanditCampResources','{','struct Point {float x,y;};',
            'constexpr Point Offsets[]={'+','.join('{'+floats(v)+'}' for v in offsets)+'};',
            'struct Box {float x,y,hx,hy,angle;};',
            'constexpr Box Collisions[]={'+','.join('{'+floats(v)+'}' for v in boxes)+'};',
            'struct Span {unsigned first,count;};',
            'constexpr Span Spans[]={'+','.join('{'+','.join(map(str,v))+'}' for v in spans)+'};',
            'constexpr unsigned PropFirst[]={'+','.join(str(manifest['assets']['BanditCamp'+str(i)]['first']) for i in range(6))+'};',
            'constexpr float PropScales[]={'+','.join(f"{manifest['assets']['BanditCamp'+str(i)]['render_scale']:.8f}f" for i in range(6))+'};',
            'struct Clip {unsigned offset,frames;float seconds;bool loop;float speed;};',
            'constexpr Clip Clips[]={'+','.join('{'+f'{o},{n},{sec:.8f}f,'+str(loop).lower()+f',{speed:.8f}f'+'}' for o,n,sec,loop,speed in descriptors)+'};']
    af=manifest['assets']['BanditActorFront'];ab=manifest['assets']['BanditActorBack']
    header+=['constexpr unsigned ActorFirst[]={'+','.join(map(str,[af['first'],af['first']+24,ab['first'],ab['first']+24]))+'};',
             'constexpr float ActorScales[]={'+','.join(f'{v:.8f}f' for v in [af['render_scale'],af['render_scale'],ab['render_scale'],ab['render_scale']])+'};','struct Blade {float ax,ay,bx,by;};',
             'constexpr Blade Blades[]={'+','.join('{'+floats(v)+'}' for v in blade)+'};']
    strike=actor['clips'][5]
    for event,label in [('Hit_Window_Open','HitOpen'),('Hit_Window_Close','HitClose')]:
        frame=next(e['frame'] for e in strike['events'] if e['name']==event)
        header.append(f'constexpr float {label}={(frame-1)/30:.8f}f;')
    for marker in layout['anchors']:
        x,y,_=marker['position'];header.append('constexpr Point '+marker['name']+'={'+floats([-x,y])+'};')
    body=actor['body_collision'];x,y,_=body['center'];w,d,_=body['dimensions']
    header+=['constexpr Box Body={'+floats([x,-y,w/2,d/2,0])+'};','}']
    (args.output/'BanditCampLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['bandit_camp']={'first':first,'assets':names}
    c['SIZE']=192;c['ANCHOR']=c['np'].array([96,144])*c['SS']
