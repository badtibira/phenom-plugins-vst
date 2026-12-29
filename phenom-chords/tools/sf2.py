import struct, numpy as np, mmap
class SF2:
    def __init__(s, path):
        f=open(path,'rb'); s.m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); s.c={}
        s._walk(12,len(s.m))
        def rec(k,fmt):
            o,n=s.c[k]; z=struct.calcsize(fmt); return [struct.unpack_from(fmt,s.m,o+i*z) for i in range(n//z)]
        s.phdr=rec('phdr','<20sHHHIII'); s.pbag=rec('pbag','<HH'); s.pgen=rec('pgen','<HH'); s.inst=rec('inst','<20sH'); s.ibag=rec('ibag','<HH'); s.igen=rec('igen','<HH'); s.shdr=rec('shdr','<20sIIIIIBbHH')
    def _walk(s,o,end):
        while o<end-8:
            t=s.m[o:o+4]; n=struct.unpack_from('<I',s.m,o+4)[0]
            if t==b'LIST': s._walk(o+12,o+8+n)
            else: s.c[t.decode('latin1')]=(o+8,n)
            o+=8+n+(n&1)
    def data(s,h):
        o=s.c['smpl'][0]; return np.frombuffer(s.m,'<i2',h[2]-h[1],o+2*h[1]).astype(np.float32)/32768
    def zones(s,bank,prog):
        """yields dict gens for each preset zone x inst zone, instrument values with preset offsets added"""
        sg=lambda v:v-65536 if v>32767 else v
        for i,p in enumerate(s.phdr[:-1]):
            if (p[2],p[1])!=(bank,prog): continue
            out=[]; pg={}
            for b in range(p[3],s.phdr[i+1][3]):
                g=dict(s.pgen[s.pbag[b][0]:s.pbag[b+1][0]])
                if 41 not in g: pg=g; continue
                g={**pg,**g}; ig={}; ins=g[41]
                for ib in range(s.inst[ins][1],s.inst[ins+1][1]):
                    q=dict(s.igen[s.ibag[ib][0]:s.ibag[ib+1][0]])
                    if 53 not in q: ig=q; continue
                    q={**ig,**q}
                    def rng(k):
                        a=q.get(k,0x7f00); c=g.get(k,0x7f00); return max(a&255,c&255),min(a>>8,c>>8)
                    kr,vr=rng(43),rng(44)
                    if kr[0]>kr[1] or vr[0]>vr[1]: continue
                    h=s.shdr[q[53]]; root=q.get(58,65535); root=h[6] if root>127 else root
                    out.append(dict(name=h[0].split(b'\0')[0].decode('latin1'),inst=s.inst[ins][0].split(b'\0')[0].decode(),key=kr,vel=vr,root=root,cents=h[7]+100*sg(q.get(51,0))+sg(q.get(52,0))+100*sg(g.get(51,0))+sg(g.get(52,0)),loop=q.get(54,0)&3,h=h,pan=sg(q.get(17,0)),att=sg(q.get(48,0))+sg(g.get(48,0)),scale=q.get(56,100),
                      ls=h[3]-h[1]+sg(q.get(2,0))+32768*sg(q.get(45,0)), le=h[4]-h[1]+sg(q.get(3,0))+32768*sg(q.get(50,0)), fc=sg(q.get(8,13500)),gens=q))
            return out
