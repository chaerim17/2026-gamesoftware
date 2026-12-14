"""Higher resolution exterior entrance, preserving all existing sprite IDs."""
def bake_cave_entrance(c):
    import numpy as np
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
    c['bake'](name,'Bear_Cave_Entrance',lambda n:True,1,[(None,0)],[0],fixed_origin=[0,0,0],tile_origin=location,tile_columns=1)
    item=c['manifest']['assets'][name]
    (c['args'].output/'CaveEntranceLayout.h').write_text('#pragma once\nnamespace CaveEntranceResources {\nconstexpr unsigned First='+str(first)+';\nconstexpr float Scale='+f"{item['render_scale']:.8f}f;\n}}\n",encoding='utf-8')
    c['manifest']['cave_entrance']={'first':first,'assets':[name],'tiles':[[*location,256,256]]}
    c['SIZE']=192
    c['ANCHOR']=np.array([96,144])*c['SS']
