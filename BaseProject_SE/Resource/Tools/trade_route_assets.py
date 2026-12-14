"""Trade-route props, exact collision parts, and a bone-attached scout."""
import json
import math


def bake_trade_route(c):
    args, manifest, np = c['args'], c['manifest'], c['np']
    catalog = json.loads((args.source/'TradeRoute/parts_catalog.json').read_text(encoding='utf-8-sig'))
    attachments = json.loads((args.source/'TradeRoute/attachment_points.json').read_text(encoding='utf-8-sig'))['attachments']
    names, tiles, boxes, spans, anchors = [], [], [], [], []
    first = len(c['records'])
    c['SIZE']=128; c['ANCHOR']=np.array([64,96])*c['SS']
    tile_columns=[1]
    def tile(columns=1):
        shapes=[(1,1)] if columns==1 else [(10,1),(5,2),(2,5),(1,10)]
        for cols,rows in shapes:
            width,height=cols*128,rows*128
            for y in range(0,c['ATLAS_H']-height+1,128):
                for x in range(0,c['ATLAS_W']-width+1,128):
                    if any(x<rx+rw and x+width>rx and y<ry+rh and y+height>ry for rx,ry,rw,rh,*_ in c['records']):continue
                    tiles.append((x,y,width,height));tile_columns[0]=cols;return x,y
        raise ValueError('No free trade-route tile; preserve the base atlas')
    for group in catalog['sets']:
        if group['set']=='Scout_Equipment_Kit':continue
        for part in group['parts']:
            name='Trade'+part['name'];source=part['name']
            c['bake'](name,source,lambda n:True,1,[(None,0)],[math.pi],fixed_origin=[0,0,0],tile_origin=tile(),tile_columns=1)
            names.append(name);start=len(boxes)
            if part.get('collision_file'):
                model=c['Glb'](source+'_Collision')
                for v,*_ in model.geometry(lambda n:True,None,0):
                    lo=v.min(axis=0);hi=v.max(axis=0)
                    boxes.append((-(lo[0]+hi[0])/2,-(lo[2]+hi[2])/2,(hi[0]-lo[0])/2,(hi[2]-lo[2])/2))
            spans.append((start,len(boxes)-start))
            markers=part.get('anchors',{})
            inspect=next((v for k,v in markers.items() if k.split('.')[0] in ('Inspect_Point','Entrance','Handoff_Point','Wait_Point')), [0,-2,0])
            anchors.append((-inspect[0],inspect[1]))
    Glb=c['Glb']
    class Scout(Glb):
        def __init__(self):
            super().__init__('Humanoid_TribalWarrior')
            self.bones={n['name']:i for i,n in enumerate(self.g['nodes'])}
            self.gear=[]
            convert=np.array([[1,0,0,0],[0,0,1,0],[0,-1,0,0],[0,0,0,1]],float)
            for item in attachments:
                part=Glb(item['part']);local=np.array(item['matrix_bone_local_row_major'])@np.linalg.inv(convert)
                self.gear.append((item['bone'],local,part.geometry(lambda n:True,None,0)))
        def geometry(self,select,clip,phase):
            body=Glb.geometry(self,lambda n:select(n) and not n.endswith('_Weapon') and not n.startswith('Cloak_'),clip,phase)
            for bone,local,parts in self.gear:
                transform=self.worlds[self.bones[bone]]@local
                for v,uv,tri,factor,texture in parts:
                    posed=(np.column_stack([v,np.ones(len(v))])@transform.T)[:,:3]
                    body.append((posed,uv,tri,factor,texture))
            return body
    frames=[('Idle',i/2) for i in range(2)]+[('Walk',i/8) for i in range(8)]
    scout=Scout();scout_names=[]
    angles=[math.pi/4,-math.pi/4,3*math.pi/4,5*math.pi/4,0,math.pi/2,math.pi,3*math.pi/2]
    for i,angle in enumerate(angles):
        name='TradeScout'+str(i);scout_names.append(name)
        c['bake'](name,'Humanoid_TribalWarrior',lambda n:True,1,frames,[angle],fixed_origin=[0,0,0],asset_override=scout,tile_origin=tile(10),tile_columns=tile_columns[0])
    def floats(row):return ','.join(f'{float(v):.8f}f' for v in row)
    header=['#pragma once','namespace TradeRouteResources {','struct Box {float x,y,hx,hy;};','struct Span {unsigned first,count;};','struct Point {float x,y;};',
        'constexpr unsigned First[]={'+','.join(str(manifest['assets'][n]['first']) for n in names)+'};',
        'constexpr float Scales[]={'+floats([manifest['assets'][n]['render_scale'] for n in names])+'};',
        'constexpr Box Boxes[]={'+','.join('{'+floats(row)+'}' for row in boxes)+'};',
        'constexpr Span Spans[]={'+','.join('{'+str(a)+','+str(b)+'}' for a,b in spans)+'};',
        'constexpr Point Inspect[]={'+','.join('{'+floats(row)+'}' for row in anchors)+'};',
        'constexpr unsigned ScoutFirst[]={'+','.join(str(manifest['assets'][n]['first']) for n in scout_names)+'};',
        'constexpr float ScoutScales[]={'+floats([manifest['assets'][n]['render_scale'] for n in scout_names])+'};','}']
    (args.output/'TradeRouteLayout.h').write_text('\n'.join(header)+'\n',encoding='utf-8')
    manifest['trade_route']={'first':first,'assets':names+scout_names,'tiles':tiles}
    c['SIZE']=192;c['ANCHOR']=np.array([96,144])*c['SS']
