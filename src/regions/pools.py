"""Read-only texture inspection and preparation for VISE on 1794606036."""
from pathlib import Path
import sys, struct, zlib
import ttpf as tx

def check(game):
    with (game/'game_scarlett_master.exe').open('rb') as f:
        f.seek(60)
        f.seek(int.from_bytes(f.read(4), 'little')+8)
        if int.from_bytes(f.read(4), 'little') != 1794606036:
            raise ValueError('Unsupported game build')

def fetch(game, key):
    check(game)
    pool = tx.read_pool_directory(game/f'data/ttdb/peds/ttdb_peds_{key & 3}_3.ttpf')
    rec = pool['records'][pool['index_of'][key]]
    info = tx.descriptor_fields(rec)
    layout = tx.Layout(info['width'],info['height'],info['mips'],info['format'],tx.tile_for_mode(info['mode']))
    data = bytearray()
    base = info['base']
    with open(pool['path'],'rb') as f:
        for row in pool['chunks']:
            start = row['va'] - base
            if start < layout.size and start+row['size']>0:
                f.seek(row['off'])
                part = f.read(row['end']-row['off']-row['pad'])
                if row['codec']&8:
                    part=zlib.decompress(part)
                if row['codec']&7:
                    import subprocess
                    exe=Path(__file__).resolve().parent.parent/'.tools/unpack.exe'
                    part=subprocess.run([str(exe),str(row['codec']&7),str(row['size'])],
                                        input=part,stdout=subprocess.PIPE,check=True).stdout
                if len(part)!=row['size'] or max(0,start)!=len(data):
                    raise ValueError((key,row))
                data.extend(part[max(0,-start):layout.size-start])
    if len(data)!=layout.size:raise ValueError('Truncated texture')
    pieces = tx.template_pieces(pool, rec, len(data)) or tx.level_pieces(layout)
    return rec, layout, data, pieces

def offsets(layout, level):
    tile=layout.tile
    pat = (tx.PATTERNS_4K if tile==4096 else tx.PATTERNS_64K)[layout.element.bit_length()-1]
    xx=[tx._part(pat,x+level.tile_x,True) for x in range(level.across)]
    for y in range(level.down):
        yy=tx._part(pat,y+level.tile_y,False)
        row=(y//layout.tile_down)*(level.stored_across//layout.tile_across)
        for x,ix in enumerate(xx):
            yield level.offset+tile*(row+x//layout.tile_across)+(yy|ix)

def rgb(k):
    return ((k>>11)*255//31, ((k>>5)&63)*255//63, (k&31)*255//31)

def decode(buf, pos):
    a,b,m=struct.unpack_from('<HHI',buf,pos)
    x,y=rgb(a),rgb(b)
    pal=[x,y,tuple((2*v+w)//3 for v,w in zip(x,y)),tuple((v+2*w)//3 for v,w in zip(x,y))]
    if a<=b:
        pal[2]=tuple((v+w)//2 for v,w in zip(x,y))
        pal[3]=(0,0,0)
    return [pal[(m>>(2*i))&3] for i in range(16)]

def view(game,key,lvl,output):
    # Visualise the game's own BC1 data for inspection without altering it.
    rec,layout,buf,_=fetch(game,key)
    assert layout.element==8
    lv=layout.levels[lvl]
    w,h=lv.across*4,lv.down*4
    scan=bytearray(h*(1+3*w))
    for i,off in enumerate(offsets(layout,lv)):
        block=decode(buf,off)
        for n,pixel in enumerate(block):
            p=1+(i//lv.across*4+n//4)*(w*3+1)+3*(i%lv.across*4+n%4)
            scan[p:p+3]=bytes(pixel)
    def chunk(k,b):
        return struct.pack('>I',len(b))+k+b+struct.pack('>I',zlib.crc32(k+b))
    output.write_bytes(bytes.fromhex('89504e470d0a1a0a')+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(scan))+chunk(b'IEND',b''))

if __name__=='__main__':
    for s in sys.argv[2:]:
        view(Path(sys.argv[1]),int(s,16),1,Path(__file__).resolve().parent.parent/'.tools'/(s+'.png'))
