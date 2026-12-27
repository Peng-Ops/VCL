"""Rebuild the gallery's detailed OBJ assets from the listed single-mesh Mint GLBs."""
import hashlib
import json
from pathlib import Path
import struct
import sys

ASSETS = ['shinto-shrine', 'wooden-garden-bridge', 'charles-bridge', 'stone-arch-bridge',
          'granite-cliff-rock', 'mountain-valley-landscape', 'white-wooden-chapel',
          'cherry-blossom-tree', 'medieval-house', 'dutch-wooden-windmill','red-lighthouse','pine-tree','cypress-tree']
OUT = Path(__file__).resolve().parents[1] / "assets/scenes/gallery/detail"


def convert(path):
    raw = path.read_bytes()
    magic, version, size, json_size, kind = struct.unpack_from("<4sIII4s", raw)
    assert (magic, version, size, kind) == (b"glTF", 2, len(raw), b"JSON")
    end = 20 + json_size
    doc = json.loads(raw[20:end])
    assert len(doc['meshes']) == len(doc['nodes']) == 1
    assert not set(doc['nodes'][0]).intersection(['translation','scale','rotation','matrix'])
    primitive, = doc['meshes'][0]['primitives']
    assert primitive.get('mode',4)==4
    def view(idx):
        v = doc['bufferViews'][idx]
        start = end + 8 + v.get('byteOffset', 0)
        assert 'byteStride' not in v
        return raw[start:start + v['byteLength']]
    def read(idx):
        a = doc['accessors'][idx]
        fmt = '<' + {'SCALAR':'1','VEC2':'2','VEC3':'3'}[a['type']] + {5123:'H',5125:'I',5126:'f'}[a['componentType']]
        rows = list(struct.iter_unpack(fmt, view(a['bufferView'])[a.get('byteOffset',0):]))
        assert len(rows)==a['count']
        return rows
    xyz,norm,uv = [read(primitive['attributes'][k]) for k in ['POSITION','NORMAL','TEXCOORD_0']]
    ids = [i+1 for i, in read(primitive['indices'])]
    assert len(xyz)==len(norm)==len(uv) and 1<=min(ids)<=max(ids)<=len(xyz) and len(ids)%3==0
    name = path.stem
    dest = OUT / name
    dest.mkdir(parents=True, exist_ok=True)
    mat = doc['materials'][primitive['material']]
    for label,tex in [('color',mat['pbrMetallicRoughness']['baseColorTexture']), ('normal',mat['normalTexture'])]:
        img = doc['images'][doc['textures'][tex['index']]['source']]
        assert img['mimeType']=='image/jpeg'
        (dest/(label+'.jpg')).write_bytes(view(img['bufferView']))
    (dest/'mesh.mtl').write_text('newmtl surface\nKd 1 1 1\nmap_Kd color.jpg\n')
    (dest/'mesh.yaml').write_text('ComplexModels:\n  - Mesh: mesh.obj\n')
    with (dest/'mesh.obj').open('w',newline='\n') as f:
        f.write('mtllib mesh.mtl\n')
        for x,y,z in xyz: f.write('v %.8g %.8g %.8g\n'%(x,y,z))
        for x,y,z in norm: f.write('vn %.8g %.8g %.8g\n'%(x,y,z))
        for u,v in uv: f.write('vt %.8g %.8g\n'%(u,1-v))
        f.write('usemtl surface\n')
        for i in range(0,len(ids),3):
            f.write('f '+' '.join(f'{v}/{v}/{v}' for v in ids[i:i+3])+'\n')
    print(name,len(ids)//3,[round(max(c)-min(c),2) for c in zip(*xyz)])
    return dict(source='https://mint.gg/free-3d-models/'+name,sha256=hashlib.sha256(raw).hexdigest(),triangles=len(ids)//3)


if __name__=='__main__':
    entries = [convert(Path(sys.argv[1])/(name+'.glb')) for name in ASSETS]
    (OUT/'manifest.json').write_text(json.dumps(entries,indent=2)+'\n')

