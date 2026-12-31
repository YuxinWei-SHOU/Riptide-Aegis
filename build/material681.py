from pathlib import Path
import struct,zlib
tex=Path('native/plugins/companion-parts/characters/aegis/pictures/aegis_trim.ttpf').read_bytes()
assert struct.unpack_from('<3Q',tex,320)==tuple(0x4352697074001610+i for i in range(3))
def page(i):
    off=(struct.unpack_from('<I',tex,24+i*8)[0]&0x1fffffff)*256
    return zlib.decompress(tex[off:])
def readBC1(data,n,u,v):
    x,y=int(u*n),int(v*n)
    bx,by=x//4,y//4
    block=(by//64*(n//512)+bx//128)*8192
    for i,a in enumerate('xyxxyyxyxyxyx'):
        if a=='x':block|=(bx&1)<<i;bx>>=1
        else:block|=(by&1)<<i;by>>=1
    a,b,k=struct.unpack_from('<HHI',data,block*8)
    def rgb(c):return ((c>>11)*255//31,(c>>5&63)*255//63,(c&31)*255//31)
    ix=(k>>(2*(x%4+y%4*4)))&3
    w=(3,0,2,1)[ix]
    return tuple((i*w+j*(3-w))//3 for i,j in zip(rgb(a),rgb(b)))
for level in range(3):
    n=2048>>level
    color,mr=page(7-level),page(11-level)
    assert len(color)==len(mr)==n*n//2
    for part,(u0,u1,v0,v1) in [('crest',(.46,.54,.689,.711)),('shin',(.18,.42,.057,.123))]:
        samples=[]
        for i in range(19):
            for j in range(19):
                u,v=u0+i*(u1-u0)/18,v0+j*(v1-v0)/18
                r,g,b=readBC1(color,n,u,v)
                m,rough,_=readBC1(mr,n,u,v)
                samples.append((r,g,b,m,rough))
                if part=='crest':assert r>g>b and r>180 and m>205 and rough<100,(level,samples[-1])
                else:assert r>2*b and b>g and m<40 and rough>80,(level,samples[-1])
        print(n,part,'mean RGB,metal,roughness',*[round(sum(q)/len(q)) for q in zip(*samples)])
