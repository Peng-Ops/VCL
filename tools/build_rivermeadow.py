"""Build a deterministic, editable OBJ scene from CC0 Kenney assets.

Python standard library only. Run from any working directory. Generated OBJ/YAML
files are committed so neither Python nor an internet connection is needed to run
the C++ application. Imported source models retain their original license files.
"""
from __future__ import annotations

from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import random
import shutil

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "assets/scenes/rivermeadow"
SOURCE = OUT / "source"
RNG = random.Random(20261211)
USED: set[Path] = set()
INSTANCES = Counter()


def smooth(a, b, x):
    t = max(0.0, min(1.0, (x-a)/(b-a)))
    return t*t*(3-2*t)


def river(z):
    return 9 + 9*math.sin(z*.020) + 3*math.sin(z*.058)


def width(z):
    return 5.0 + .7*math.sin(z*.027)


def terrain(x, z):
    # A flat village terrace meets rolling meadows and a continuous river bed.
    base = 2.2 + 1.1*math.sin(x*.035)*math.cos(z*.034)
    base += 2.4*math.sin(x*.016+z*.009)**2
    village = (1-smooth(19, 32, abs(x+27))) * (1-smooth(28, 44, abs(z+15)))
    base = base*(1-village) + 2.65*village
    d = abs(x-river(z))
    bank = smooth(width(z)-.6, width(z)+5, d)
    return -1.25*(1-bank) + base*bank


def path_distance(x, z):
    # Village lane, bridge approach and the right-bank meadow trail.
    segments = [((-25,-43),(-25,18)),((-25,8),(34,8)),((-47,-16),(-12,-16)),((34,8),(48,65))]
    result = 1e6
    for (ax,az),(bx,bz) in segments:
        dx,dz=bx-ax,bz-az
        t=max(0,min(1,((x-ax)*dx+(z-az)*dz)/(dx*dx+dz*dz)))
        result=min(result,math.hypot(x-ax-t*dx,z-az-t*dz))
    return result


class Obj:
    def __init__(self, name):
        self.name=name
        self.positions=[]
        self.normals=[]
        self.uv=[]
        self.faces=[]
        self.materials={}

    def material(self, name, color, texture=None):
        self.materials[name]=(tuple(color),texture)
        return name

    def triangle(self, points, material):
        a,b,c=points
        u=[b[i]-a[i] for i in range(3)];v=[c[i]-a[i] for i in range(3)]
        n=(u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0])
        length=math.sqrt(sum(t*t for t in n))
        if length<1e-9: return
        n=tuple(t/length for t in n)
        ni=len(self.normals)+1;self.normals.append(n)
        ids=[]
        for p in points:
            self.positions.append(p);self.uv.append((0,0))
            ids.append((len(self.positions),len(self.uv),ni))
        self.faces.append((material,ids))

    def quad(self, a,b,c,d,material):
        self.triangle((a,b,c),material);self.triangle((a,c,d),material)

    def box(self, center, size, material):
        x,y,z=center;dx,dy,dz=[v*.5 for v in size]
        p=[(x+sx*dx,y+sy*dy,z+sz*dz) for sx,sy,sz in
           [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]]
        for a,b,c,d in [(0,3,2,1),(4,5,6,7),(0,4,7,3),(1,2,6,5),(3,7,6,2),(0,1,5,4)]:
            self.quad(p[a],p[b],p[c],p[d],material)

    def import_model(self, pack, name, position, scale=1., yaw=0.):
        path=SOURCE/pack/(name+".obj")
        USED.add(path);INSTANCES[pack+"/"+name]+=1
        sx,sy,sz=(scale,scale,scale) if isinstance(scale,(int,float)) else scale
        c,s=math.cos(yaw),math.sin(yaw)
        px,py,pz=position
        offsets=(len(self.positions),len(self.uv),len(self.normals))
        counts=[0,0,0];material=None
        # Original material names can recur across models; merge equal definitions.
        mtlpath=path.with_suffix('.mtl');USED.add(mtlpath)
        material_map={};current=None;color=(1,1,1);texture=None
        def register():
            if current is None:return
            # Keep original meshes intact, but curate a coherent meadow palette.
            chosen=color
            if pack=='nature-kit':
                chosen={
                    'leafsGreen':(.32,.49,.20), 'leafsDark':(.23,.39,.22),
                    'grass':(.39,.55,.21), 'woodBark':(.43,.29,.17),
                    'woodBarkDark':(.35,.23,.15),
                    'dirt':(.48,.49,.43) if name.startswith('rock') else (.51,.37,.23),
                }.get(current,color)
            signature=json.dumps([pack,current,chosen,texture])
            key=pack.replace('-','_')+'_'+hashlib.sha256(signature.encode()).hexdigest()[:10]
            self.material(key,chosen,texture);material_map[current]=key
        for line in mtlpath.read_text().splitlines():
            p=line.split()
            if not p:continue
            if p[0]=='newmtl':
                register();current=p[1];color=(1,1,1);texture=None
            elif p[0]=='Kd':color=tuple(map(float,p[1:4]))
            elif p[0]=='map_Kd':
                original=path.parent/' '.join(p[1:]);USED.add(original)
                texture='textures/'+pack+'_'+original.name
                target=OUT/texture;target.parent.mkdir(exist_ok=True)
                if not target.exists():shutil.copy2(original,target)
        register()
        for line in path.read_text().splitlines():
            p=line.split()
            if not p:continue
            if p[0]=='v':
                x,y,z=map(float,p[1:4]);x*=sx;y*=sy;z*=sz
                self.positions.append((px+c*x+s*z,py+y,pz-s*x+c*z));counts[0]+=1
            elif p[0]=='vn':
                x,y,z=map(float,p[1:4]);x/=sx;y/=sy;z/=sz
                n=(c*x+s*z,y,-s*x+c*z);length=math.sqrt(sum(t*t for t in n))
                self.normals.append(tuple(t/length for t in n));counts[2]+=1
            elif p[0]=='vt':self.uv.append(tuple(map(float,p[1:3])));counts[1]+=1
            elif p[0]=='usemtl':material=material_map[p[1]]
            elif p[0]=='f':
                if material is None:raise ValueError('Missing material '+str(path))
                ids=[]
                for token in p[1:]:
                    parts=token.split('/')
                    if len(parts)!=3 or not all(parts):raise ValueError('Expected v/vt/vn in '+str(path))
                    local=list(map(int,parts))
                    ids.append(tuple(offsets[i]+(v if v>0 else counts[i]+v+1) for i,v in enumerate(local)))
                for i in range(1,len(ids)-1):self.faces.append((material,[ids[0],ids[i],ids[i+1]]))

    def write(self):
        with (OUT/(self.name+'.obj')).open('w',encoding='utf-8',newline='\n') as f:
            f.write('# Deterministic Rivermeadow composition; see SOURCES.md\nmtllib '+self.name+'.mtl\n')
            for p in self.positions:f.write('v '+' '.join(f'{v:.5f}' for v in p)+'\n')
            for p in self.uv:f.write('vt '+' '.join(f'{v:.6f}' for v in p)+'\n')
            for p in self.normals:f.write('vn '+' '.join(f'{v:.6f}' for v in p)+'\n')
            for mat in sorted(self.materials):
                f.write('usemtl '+mat+'\n')
                for material,ids in self.faces:
                    if material==mat:f.write('f '+' '.join('/'.join(str(i) for i in v) for v in ids)+'\n')
        with (OUT/(self.name+'.mtl')).open('w',encoding='utf-8',newline='\n') as f:
            for name,(color,texture) in sorted(self.materials.items()):
                f.write('newmtl '+name+'\nKd '+' '.join(str(v) for v in color)+'\n')
                if texture:f.write('map_Kd '+texture+'\n')
                f.write('\n')
        print(f'{self.name}: {len(self.faces):,} triangles, {len(self.materials)} materials')


def build():
    OUT.mkdir(parents=True,exist_ok=True)
    world=Obj('landscape')
    grasses=[world.material('meadow_'+str(i),c) for i,c in enumerate([
        (.42,.58,.24),(.46,.61,.27),(.48,.62,.29),(.44,.59,.25),(.50,.63,.30),(.45,.60,.26)])]
    dirt=world.material('warm_earth',(.63,.50,.32))
    sand=world.material('riverbank_sand',(.67,.64,.45))
    wood=world.material('bridge_wood',(.39,.25,.14))
    rail=world.material('bridge_rail',(.53,.36,.20))
    stone=world.material('foundation_stone',(.46,.47,.39))
    # Unbroken terrain below the water prevents open seams when viewed from above.
    step=3
    for z in range(-195,151,step):
        for x in range(-180,181,step):
            points=[(xx,terrain(xx,zz),zz) for xx,zz in [(x,z),(x,z+step),(x+step,z+step),(x+step,z)]]
            cx,cz=x+step*.5,z+step*.5
            bank=abs(cx-river(cz))-width(cz)
            if path_distance(cx,cz)<1.9 and bank>1.5: mat=dirt
            elif bank<1.5:mat=sand
            else:mat=grasses[int((math.sin(cx*.042)+math.cos(cz*.038)+2)*1.2)%len(grasses)]
            world.quad(*points,mat)

    # Assembled Kenney wall/door/window modules: no hand-written substitute houses.
    homes=[(-37,-34,2,2,2),(-15,-34,2,2,1),(-38,-17,2,2,1),(-13,-17,2,2,2),
           (-38,1,2,2,1),(-14,0,2,2,1),(-51,-30,2,2,1),(-50,-8,2,2,1),(-28,-49,3,2,2)]
    def house(x,z,nx,nz,stories):
        unit=3.1;base=terrain(x,z)-.05;w=nx*unit;d=nz*unit
        world.box((x,base+.13,z),(w+.35,.4,d+.35),stone)
        for level in range(stories):
            for side in range(4):
                count=nz if side%2==0 else nx
                angle=side*math.pi/2
                for j in range(count):
                    offset=(j-(count-1)/2)*unit
                    if side==0:cx,cz=x+w/2-unit/2,z+offset
                    elif side==1:cx,cz=x+offset,z-d/2+unit/2
                    elif side==2:cx,cz=x-w/2+unit/2,z-offset
                    else:cx,cz=x-offset,z+d/2-unit/2
                    model='wall-window-shutters'
                    if level==0 and side==3 and j==count//2:model='wall-door'
                    elif (j+side+level)%3==0:model='wall'
                    world.import_model('fantasy-town-kit',model,(cx,base+level*unit,cz),unit,angle)
        top=base+stories*unit
        # The kit roof is a half-roof: mirrored slopes meet at the central ridge.
        for sign in [-1,1]:
            world.import_model('fantasy-town-kit','roof-gable',(x+sign*w/4,top,z),(w/2,4.,d+.5),0 if sign<0 else math.pi)
        world.import_model('fantasy-town-kit','chimney',(x+w*.25,top+1.1,z-d*.25),2.3)
    for h in homes:house(*h)

    # Windmill landmark on the outer village terrace.
    mx,mz=-55,16;my=terrain(mx,mz)
    plaster=world.material('mill_plaster',(.86,.80,.62))
    roofmat=world.material('mill_roof',(.35,.25,.20))
    sides=12
    for i in range(sides):
        a=i*2*math.pi/sides;b=(i+1)*2*math.pi/sides
        p=lambda angle,y,r:(mx+math.cos(angle)*r,y,mz+math.sin(angle)*r)
        world.quad(p(a,my,2.6),p(a,my+10,1.7),p(b,my+10,1.7),p(b,my,2.6),plaster)
        world.triangle((p(a,my+10,2.1),(mx,my+13,mz),p(b,my+10,2.1)),roofmat)
    world.import_model('fantasy-town-kit','windmill',(mx,my+8,mz+2.1),3.,-math.pi/2)

    # A curved timber footbridge; bank-to-bank endpoints meet the approach path.
    bz=8;bc=river(bz);half=width(bz)+5.2
    for i in range(34):
        xx=bc-half+(i+.5)*(half*2/34)
        t=(xx-bc)/half
        deck=2.55+.65*(1-t*t)
        world.box((xx,deck,bz),(half*2/34-.035,.24,3.9),wood)
    for i in range(9):
        xx=bc-half+i*half*2/8;t=(xx-bc)/half;deck=2.55+.65*(1-t*t)
        for zz in [bz-2,bz+2]:
            world.box((xx,deck+.65,zz),(.22,1.7,.22),rail)
            if i<8:world.box((xx+half/8,deck+1.2,zz),(half/4+.1,.16,.18),rail)
    for xx in [bc-half*.65,bc+half*.65]:
        for zz in [bz-1.4,bz+1.4]:world.box((xx,.8,zz),(.5,4.8,.5),wood)

    # Small-scale town props and market stalls enrich walking views.
    for x,z in [(-20,9),(-29,-5),(-42,-22)]:
        world.import_model('fantasy-town-kit','cart',(x,terrain(x,z),z),2.6,RNG.uniform(0,6.28))
    for x,z in [(-18,-8),(-18,-4),(-32,9)]:
        world.import_model('fantasy-town-kit','stall-bench',(x,terrain(x,z),z),3.2)
    for x in [-46,-42,-38,-34]:
        world.import_model('fantasy-town-kit','fence',(x,terrain(x,13),13),3.4,math.pi/2)

    occupied=[(x,z,nx*3.1/2+2,nz*3.1/2+2) for x,z,nx,nz,_ in homes]+[(mx,mz,5,5)]
    def available(x,z,margin=0):
        if abs(x-river(z)) < width(z)+4+margin:return False
        if path_distance(x,z)<3+margin:return False
        return not any(abs(x-hx)<hw+margin and abs(z-hz)<hd+margin for hx,hz,hw,hd in occupied)
    # Deliberate framing trees, followed by reproducible scattered woodland.
    trees=[(-52,35,9),(-55,38,8),(46,30,9),(-58,-48,8),(-5,-44,8)]
    for _ in range(145):
        x=RNG.uniform(-115,115);z=RNG.uniform(-130,105)
        clear_view=(-8<x<38 and 12<z<58) or math.hypot(x-65,z-76)<9 or math.hypot(x+1,z+56)<7
        if available(x,z,1.5) and not clear_view:trees.append((x,z,RNG.uniform(5,9)))
    for x,z,height in trees:
        world.import_model('nature-kit',RNG.choice(['tree_oak','tree_default','tree_detailed','tree_pineRoundA']),
                           (x,terrain(x,z)-.05,z),height,RNG.uniform(0,math.tau))
    for _ in range(125):
        x,z=RNG.uniform(-90,90),RNG.uniform(-110,95)
        if available(x,z):
            world.import_model('nature-kit',RNG.choice(['rock_largeA','rock_largeB','rock_largeC']),
                               (x,terrain(x,z)-.08,z),RNG.uniform(1.2,3.4),RNG.uniform(0,math.tau))
    # Grass silhouettes and flower patches, with open areas kept for readability.
    for _ in range(1250):
        x,z=RNG.uniform(-80,90),RNG.uniform(-85,85)
        if available(x,z):
            name=RNG.choice(['grass','grass_large','flower_yellowA','flower_purpleA','flower_redA'])
            world.import_model('nature-kit',name,(x,terrain(x,z),z),RNG.uniform(.55,1.15),RNG.uniform(0,math.tau))
    # A small wheat field beside the village.
    for ix in range(8):
        for iz in range(10):
            x,z=-61+ix*.9,-52+iz*.9
            world.import_model('nature-kit','crops_wheatStageB',(x,terrain(x,z),z),1.4)
    # Distant ridges form a world-space horizon rather than a background picture.
    mountain=[world.material('ridge_'+str(i),c) for i,c in enumerate([(.43,.55,.46),(.44,.57,.52),(.53,.64,.60)])]
    for row in range(3):
        for i in range(16):
            x=-220+i*30+RNG.uniform(-9,9);z=-160-row*37
            h=RNG.uniform(15,29)+row*5;r=RNG.uniform(30,47)
            apex=(x+RNG.uniform(-5,5),h,z)
            for j in range(7):
                a=j*math.tau/7;b=(j+1)*math.tau/7
                world.triangle(((x+math.cos(a)*r,0,z+math.sin(a)*r),apex,(x+math.cos(b)*r,0,z+math.sin(b)*r)),mountain[row])
    world.write()

    water=Obj('river');watermat=water.material('river_water',(.20,.60,.66))
    for zi in range(-200,157):
        for j in range(6):
            def p(z,k):return (river(z)+(k/6*2-1)*(width(z)+.3),.1,z)
            water.quad(p(zi,j),p(zi+1,j),p(zi+1,j+1),p(zi,j+1),watermat)
    water.write()
    common='''Reflection: Empirical
AmbientIntensity: [0.35, 0.4, 0.45]
Cameras:
  - Eye: [65, 34, 76]
    Target: [-9, 3, -14]
    Up: [0, 1, 0]
    Fovy: 53
    ZNear: 0.15
    ZFar: 650
Lights:
  - Type: Directional
    Direction: [-0.6, 1, 0.45]
    Intensity: [1.12, 1.03, 0.85]
ComplexModels:
  - Mesh: '''
    for name in ['landscape','river']:(OUT/(name+'.yaml')).write_text(common+name+'.obj\n',encoding='utf-8')
    manifest={
        'seed':20261211,
        'source_models':sorted(str(p.relative_to(OUT)).replace('\\','/') for p in USED if p.suffix=='.obj'),
        'instances':dict(sorted(INSTANCES.items())),
        'land_triangles':len(world.faces), 'water_triangles':len(water.faces),
        'bounds':{axis:[min(p[i] for p in world.positions),max(p[i] for p in world.positions)]
                  for i,axis in enumerate(['x','y','z'])},
    }
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(f'Imported {sum(INSTANCES.values())} model instances from {len(manifest["source_models"])} source meshes.')


if __name__=='__main__':build()
