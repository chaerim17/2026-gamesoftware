"""Higher resolution exterior entrance, preserving all existing sprite IDs."""
def bake_cave_entrance(c):
    import numpy as np
    import math
    c['SIZE']=256
    c['ANCHOR']=np.array([128,192])*c['SS']
    location=None
    for y in range(0,c['ATLAS_H']-255,128):
        for x in range(0,c['ATLAS_W']-255,128):
            if not any(x<rx+rw and x+256>rx and y<ry+rh and y+256>ry for rx,ry,rw,rh,*_ in c['records']):
                location=(x,y)
                break
        if location:break
    if location is None:raise ValueError('No free 256px cave entrance tile; preserve existing atlas')
    first=len(c['records'])
    name='CaveEntranceDetail'
    Glb=c['Glb']
    class RockyEntrance(Glb):
        def __init__(self): super().__init__('Bear_Cave_Entrance')
        def geometry(self,select,clip,phase):
            parts=Glb.geometry(self,lambda n:select(n) and not n.startswith('Entrance_Cliff_Block') and n!='Dark_Inner_Roof',clip,phase)
            # 아치 뒤를 메우는 불규칙한 바위 둔덕. 정면 입구는 비워 둠.
            vertices=[]
            radial,layers=24,7
            for row in range(layers+1):
                phi=row/layers*math.pi/2
                for col in range(radial):
                    theta=col/radial*math.tau
                    rough=1+.065*math.sin(theta*5+row*.7)+.035*math.cos(theta*9-row)
                    vertices.append([5.2*math.cos(phi)*math.cos(theta)*rough,4.1*math.sin(phi),-1.4+3*math.cos(phi)*math.sin(theta)*rough])
            faces=[]
            for row in range(layers):
                for col in range(radial):
                    a=row*radial+col;b=row*radial+(col+1)%radial;c1=(row+1)*radial+col;d=(row+1)*radial+(col+1)%radial
                    for face in ((a,c1,b),(b,c1,d)):
                        center=np.mean([vertices[i] for i in face],axis=0)
                        if any(vertices[i][2]>-.4 and abs(vertices[i][0])<2.2 and vertices[i][1]<3.1 for i in face):continue
                        faces.append(face)
            rock=(np.array(vertices),np.zeros((len(vertices),2)),np.array(faces),np.array([.14,.15,.115,1]),None)
            parts=[(v,uv,tri,np.array(factor)*np.array([.66,.69,.66,1]),tex) for v,uv,tri,factor,tex in parts]
            return [rock]+parts
    c['bake'](name,'Bear_Cave_Entrance',lambda n:True,1,[(None,0)],[0],fixed_origin=[0,0,0],tile_origin=location,tile_columns=1,asset_override=RockyEntrance())
    item=c['manifest']['assets'][name]
    (c['args'].output/'CaveEntranceLayout.h').write_text('#pragma once\nnamespace CaveEntranceResources {\nconstexpr unsigned First='+str(first)+';\nconstexpr float Scale='+f"{item['render_scale']:.8f}f;\nconstexpr float MinX=-5.8f,MinY=-4.8f,MaxX=5.8f,MaxY=1.8f;\nstruct Box {{float x,y,hx,hy;}};\nconstexpr Box RockBoxes[]={{{{0,-2.3f,5.3f,2.1f}},{{-3.7f,.6f,1.6f,1.2f}},{{3.7f,.6f,1.6f,1.2f}}}};\n}}\n",encoding='utf-8')
    c['manifest']['cave_entrance']={'first':first,'assets':[name],'tiles':[[*location,256,256]]}
    c['SIZE']=192
    c['ANCHOR']=np.array([96,144])*c['SS']
