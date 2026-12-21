"""Build private VISE templates locally, never modify the game installation.
Run python -B src/regions/prepare.py GAME OUTPUT. Requires vicerpf and Pillow.
The optional unpack helper is only used for BCPack-compressed part ID maps.
"""
import struct
import sys
from pathlib import Path
import vicerpf
from pools import check, fetch, offsets, decode
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'.tools/decoder'))
from PIL import Image

heads = [0x43C1BFCBEEFC5EC2,0xE2D403B69A7123DD,0x535CC4DEB6BBEC59]
ids = [0xD7AACCDAD8592C0C,0x248BBB2E084089A5]
meshes = [
    (0x204b08c8249cfe0d,0xb37e2bbf41f5c846),
    (0xc94b809d278e62d5,0xe128b5c185073e03),
    (0x2273bad28e558a2e,0x572a08385fe1c0e7),
    (0x4c2acd42a3a6cb6b,0x53f8e125bf6cb0b1),
    (0x14e4f55c6a727998,0x49556a691e153c24)]
strand_offsets=[(236548,213348),(21908,20844),(20868,18448),(236824,283228),(129088,131372)]
sets='Black_Jet Gray_Medium Gray_White Brown_Dark Neon_Orange Neon_Red Neon_Magenta Purple_Light Neon_Blue Blue_Baby Neon_Teal Green_Lime Neon_Yellow'.split()

def section(data, idx):
    return 80+sum((struct.unpack_from('<I',data,12+i*16)[0]+15)&~15 for i in range(idx-1))

def tags(data,mesh):
    sig=struct.pack('<Q',mesh)
    pos=data.index(sig)
    assert data[pos+32:pos+40]==sig
    ref,n=struct.unpack_from('<QH',data,pos+16)
    assert ref&0xfffff==2
    out={}
    for i in range(n):
        key,size,p=struct.unpack_from('<I4xI4xQ',data,section(data,2)+(ref>>20)+24*i)
        if size==1 and p&0xfffff==3:out[key]=section(data,3)+(p>>20)
    return out

def partmap(game,cat):
    _,l,data,_=fetch(game,ids[cat])
    raw=b''.join(data[p:p+16] for p in offsets(l,l.levels[0]))
    im=Image.frombytes('RGBA',(1024,1024),raw,'bcn',(7,'BC7'))
    return im.tobytes()

# Codes 1..7 follow the material IDs, 8..10 are the painted eye, then
# ear tips, extra face markings, tooth, crown. UV landmarks use a 512 grid.
def region(cat,x,y,rgb,p):
    r,g,b=rgb
    if cat:
        eye=326<x<433 and y<92
        u,v=(x-401)/24,(y-50)/38
        iris=(b>r+13 and b>g+5)
        if eye and r>b+18 and r>100:eye=False
    else:
        eye=422<x<511 and 346<y<426
        u,v=(x-485)/23.5,(y-388)/31
        iris=(r>b+15 and r>g+5 and u*u+v*v<1.14)
    if eye and (p==7 or iris or max(rgb)-min(rgb)<16 and min(rgb)>105):
        if u*u+v*v<.44 and (max(rgb)<87 or (cat and r<92 and b<165)):return 9
        if not cat and u*u+v*v<.29 and r<175 and g<115 and b<80:return 9
        if cat and not iris and max(rgb)-min(rgb)>30:return 0
        if (iris or u*u+v*v<1.03) and min(rgb)<219:return 8
        if min(rgb)>85 and max(rgb)-min(rgb)<35:return 10
        return 0
    if p==7:return 0
    if cat:
        if x<78 and y>451:return 13
        if 222<x<294 and 358<y<388 and g<145:return 4
        if 148<x<367 and y>418 and g<154:return 5
        if 188<x<322 and 379<y<457 and g>168:return 3
        if x<208 and y<65 and min(rgb)<84:return 6
        if 180<x<333 and 141<y<203 and g>175:return 12
        if 126<x<386 and 116<y<258 and p==1:return 2
        if p==6:return 7
        if y>353 and (x<146 or x>366):return 11
    else:
        if 454<x and 180<y<253 and max(rgb)<85:return 6
        if 110<x<182 and 315<y<410 and (p==2 or min(rgb)>84):return 13
        if (x<56 and 266<y<397 or 343<x<403 and 294<y<411) and r>g+38:return 7
        if 198<x<305 and 363<y<435 and (p==3 or max(rgb)<65 and r-g<15):return 4
        if y>405 and (x<240 or x>272):
            return 5 if p==4 or (128<x<235 or 278<x<385) else 11
        if y>152 and y<390 and (min(rgb)>98 and max(rgb)-min(rgb)<60 or
              ((x<186 or x>325) and 177<y<295 and (x<136 or x>376))):return 2
        if 184<x<329 and 224<y<365:
            if r<169 and y<300 and (x<247 or x>267):return 12
            return 3
    if 154<x<358 and y<126:return 14
    if p in (3,4,5,6):return p+1
    return 1

def texture(game,index):
    key=heads[index]
    rec,layout,stock,pieces=fetch(game,key)
    assert layout.element==8 and layout.size==700416 and len(pieces)<=32
    # VISE DGTX v2 replacement, owned data only. The GPU base is assigned at load.
    prefix=bytearray(512)
    struct.pack_into('<4sIIIQ',prefix,0,b'DGTX',2,1,layout.tile,key)
    prefix[24:40]=rec
    struct.pack_into('<I',prefix,32,struct.unpack_from('<I',rec,8)[0]&~0x1fffff)
    struct.pack_into('<II',prefix,40,len(stock),len(pieces))
    struct.pack_into('<%dI'%len(pieces),prefix,48,*pieces)
    rel=('data/ttdb/peds/ttdb_peds_%d_3.ttpf'%(key&3)).replace('/',chr(92)).encode()
    struct.pack_into('<H',prefix,176,len(rel));prefix[178:178+len(rel)]=rel
    cat=index==2
    part=partmap(game,cat)
    mask=bytearray(len(stock)*2)
    counts=[0]*15
    for mip,level in enumerate(layout.levels):
        for i,off in enumerate(offsets(layout,level)):
            x0=i%level.across*4
            y0=i//level.across*4
            for j,pixel in enumerate(decode(stock,off)):
                x=((x0+j%4)<<mip)+(1<<mip)//2
                y=((y0+j//4)<<mip)+(1<<mip)//2
                start=4*(1024*y+x)
                part_id=min(7,part[start]//4) if part[start+3]>120 else -1
                code=region(cat,x/2,y/2,pixel,part_id)
                if mip==0:counts[code]+=1
                mask[off*2+j]=code
    print('head',index,'region pixels',counts,flush=True)
    assert min(counts[1:])>0
    return prefix+stock+mask

def prepare(game,out):
    check(game)
    out.mkdir(exist_ok=True,parents=True)
    exe=str(game/'game_scarlett_master.exe')
    packs=vicerpf.Archive(str(game/'packs.rpf'),exe)
    sets_db=packs.read('699699398bb24e9a.zmt')
    for s in sets:
        name=(s+('_001' if s=='Brown_Dark' else '_000')).encode()
        assert struct.pack('<H',len(name))+name in sets_db
    for j,ch in enumerate('cmgsb'):
        h=vicerpf.name_hash('packs/base/models/metapeds_'+ch)[0]
        data=packs.read('%016x.zmt'%h)
        for mesh,off in zip(meshes[j],strand_offsets[j]):
            t=tags(data,mesh)
            assert t[0x3938f375]==off and data[off:off+4]==bytes.fromhex('4af37d29')
            assert data[t[0x86a7e2f6]:t[0x86a7e2f6]+4]==bytes.fromhex('8060c0ba')
            print(ch,hex(mesh),off,'Albedo_White_000')
        (out/('strand-'+ch+'.bin')).write_bytes(data)
    data=vicerpf.Archive(str(game/'data.rpf'),exe)
    table=data.read('4cea80659ef19fb7.zmt')
    assert len(table)==17406784
    (out/'materials.bin').write_bytes(table)
    for index in range(3):
        (out/f'face-{index}.bin').write_bytes(texture(game,index))

if __name__=='__main__':
    prepare(Path(sys.argv[1]),Path(sys.argv[2]))
