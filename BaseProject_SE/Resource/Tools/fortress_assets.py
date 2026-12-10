"""Modular ruined fortress: cutaway visuals, full ground collisions and shared markers."""
import json
import math


def bake_fortress(c):
    args,manifest,np=c['args'],c['manifest'],c['np']
    folder=args.source/'RuinedFortress'
    layout=json.loads((folder/'site_layout.json').read_text(encoding='utf-8-sig'))
    first=len(c['records']);names=[];tiles=[]
    c['SIZE']=256;c['ANCHOR']=np.array([128,192])*c['SS']
    def free_tile():
        for y in range(0,c['ATLAS_H'],256):
            for x in range(0,c['ATLAS_W'],256):
                if (x,y) in tiles:continue
                if any(x<r[0]+r[2] and x+256>r[0] and y<r[1]+r[3] and y+256>r[1] for r in c['records']):continue
                tiles.append((x,y));return x,y
        raise ValueError('No free 256px fortress tile; existing sprites must not be overwritten')
    def boxes(source):
        mesh=c['Glb'](source);mesh.geometry(lambda name:name.startswith('COL_'),None,0)
        result=[]
        for i,node in enumerate(mesh.g['nodes']):
            if 'mesh' not in node or not node.get('name','').startswith('COL_'):continue
            matrix=mesh.worlds[i]
            angle=math.atan2(-matrix[2,0],matrix[0,0]);co,si=math.cos(angle),math.sin(angle)
            vertices=np.concatenate([mesh.accessor(p['attributes']['POSITION']) for p in mesh.g['meshes'][node['mesh']]['primitives']])
            v=(np.column_stack([vertices,np.ones(len(vertices))])@matrix.T)[:,:3]
            if v[:,1].min()>=1.6 or v[:,1].max()<=.15:continue
            u=co*v[:,0]-si*v[:,2];w=si*v[:,0]+co*v[:,2]
            uc=(u.min()+u.max())/2;wc=(w.min()+w.max())/2
            x=co*uc+si*wc;z=-si*uc+co*wc
            result.append([-x,-z,(u.max()-u.min())/2,(w.max()-w.min())/2,angle+math.pi])
        return result
    sources=['Ruined_Fortress_Gate','Fortress_Wall_Straight','Fortress_Wall_Corner','Fortress_Wall_End',
             'Fortress_Wall_Collapsed','Fortress_Interior_Rubble','Fortress_Battle_Edge_Props','Fortress_Outer_Terrain']
    counts=[1,2,4,2,2,1,1,1];ids=[];scales=[];base_boxes=[]
    for asset,(source,count) in enumerate(zip(sources,counts)):
        model=c['Glb'](source);excluded=set()
        if asset==0:
            def exclude(i):
                excluded.add(model.g['nodes'][i].get('name',''))
                for child in model.g['nodes'][i].get('children',[]):exclude(child)
            for i,node in enumerate(model.g['nodes']):
                if node.get('name')=='Gate_Stone_Arch':exclude(i)
            excluded.add('Gate_Arch_Masonry')
        row=[];sizes=[]
        for direction in range(count):
            name=f'Fortress{asset}Direction{direction}'
            c['bake'](name,source,lambda name:name not in excluded,1,[(None,0)],[math.pi+direction*math.pi/2],
                      fixed_origin=[0,0,0],tile_origin=free_tile(),tile_columns=1,asset_override=model)
            names.append(name);row.append(manifest['assets'][name]['first']);sizes.append(manifest['assets'][name]['render_scale'])
        ids.append([row[i%count] for i in range(4)]);scales.append([sizes[i%count] for i in range(4)])
        base_boxes.append(boxes(source+'_Collision'))
    module_ids={'Wall_Straight':1,'Wall_Corner':2,'Wall_End':3,'Wall_Collapsed':4}
    assets={name:i for i,name in enumerate(sources)};placements=[];foundations=[]
    for item in layout['placements']:
        asset=module_ids[item['wall_module']] if 'wall_module' in item else assets[item['asset']]
        x,y,_=item['position'];direction=round(item['yaw']/(math.pi/2))%4
        # The camera sees the south and east faces. Keep their footprint but omit their tall visual wall.
        cut=bool(item.get('front_occluder')) or ('wall_module' in item and -x>20)
        placements.append([asset,direction,-x,y,cut])
        if cut:
            co,si=math.cos(item['yaw']),math.sin(item['yaw'])
            for bx,by,hx,hy,angle in base_boxes[asset]:
                foundations.append([-x+co*bx+si*by,y-si*bx+co*by,hx,hy,angle+item['yaw']])
    collisions=boxes('Ruined_Fortress_Site_Collision')
    assert collisions
    def floats(v):return ','.join(f'{float(x):.8f}f' for x in v)
    header=['#pragma once','namespace FortressResources','{',
            'constexpr unsigned First[8][4]={'+','.join('{'+','.join(map(str,r))+'}' for r in ids)+'};',
            'constexpr float Scales[8][4]={'+','.join('{'+floats(r)+'}' for r in scales)+'};',
            'struct Box {float x,y,hx,hy,angle;};',
            'constexpr Box Collisions[]={'+','.join('{'+floats(v)+'}' for v in collisions)+'};',
            'constexpr Box Foundations[]={'+','.join('{'+floats(v)+'}' for v in foundations)+'};',
            'struct Placement {int asset,direction;float x,y;bool cut;};',
            'constexpr Placement Placements[]={'+','.join('{'+f'{a},{d},'+floats([x,y])+','+str(cut).lower()+'}' for a,d,x,y,cut in placements)+'};',
            'struct Point {float x,y;};']
    for name in ['External_Approach','Forest_Route_Approach','Front_Route_Merge','Gate_Pass','Gate_Inside',
                 'Courtyard_Center','Battle_Arena_Center','Retreat']:
        p=next(m['position'] for m in layout['anchors'] if m['name']==name)
        header.append('constexpr Point '+name+'={'+floats([-p[0],p[1]])+'};')
    header.append('}')
    (args.output/'FortressLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['fortress']={'first':first,'assets':names,'tiles':tiles,'collision_count':len(collisions)}
    c['SIZE']=192;c['ANCHOR']=np.array([96,144])*c['SS']
