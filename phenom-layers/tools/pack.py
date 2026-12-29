import sf2, numpy as np, soundfile as sf, io, struct, sys, os
from concurrent.futures import ThreadPoolExecutor
s=sf2.SF2('/usr/share/sounds/sf2/MuseScore_General_Full.sf2')
# name, category, program, instrument filter, name filter, max zones, seconds (0 = sustained loop)
L=[('Concert Grand','Keys',0,'','',13,8),('Tine Piano','Keys',4,'','',9,7),('Harpsichord','Keys',6,'','',8,4),('Celesta','Keys',8,'','',7,3),('Music Box','Keys',10,'','',5,3),
('Vibraphone','Mallets',11,'','',8,6),('Marimba','Mallets',12,'','',6,2.2),('Tubular Bells','Mallets',14,'','',1,7),('Kalimba','Mallets',108,'','',6,2.5),
('Tonewheel Organ','Keys',17,'','',10,0),('Church Organ','Keys',19,'','',11,0),('Accordion','Keys',21,'','',6,0),
('Nylon Guitar','Plucked',24,'','',9,5),('Steel Guitar','Plucked',25,'','',9,6),('Jazz Guitar','Plucked',26,'','',9,4),('Harp','Plucked',46,'','',11,5),('Dulcimer','Plucked',15,'','',6,5),('Sitar','Plucked',104,'','',7,5),('Pizzicato Strings','Plucked',45,'','_v1',12,1.6),
('Upright Bass','Plucked',32,'','',7,4),('Finger Bass','Plucked',33,'','',7,5),
('String Orchestra','Strings',49,'','_v1',14,0),('Tremolo Strings','Strings',44,'','_v1',12,0),('Solo Violin','Strings',40,'','',9,0),('Solo Cello','Strings',42,'Cello_M','',9,0),
('Choir Aah','Voices',52,'','',11,0),('Choir Ooh','Voices',53,'','',7,0),('Solo Voice','Voices',85,'','Solo Vox',5,0),
('Brass Section','Winds',61,'','',8,0),('French Horns','Winds',60,'','',7,0),('Trumpet','Winds',56,'','',6,0),('Tenor Sax','Winds',66,'','',8,0),('Flute','Winds',73,'','',8,0),('Clarinet','Winds',71,'','',8,0),('Pan Flute','Winds',75,'','',7,0),('Shakuhachi','Winds',77,'','',1,0)]
def norm(a):
    m=np.abs(a).max(); w=8192; p=np.convolve((a**2).mean(axis=1),np.ones(w)/w,'valid').max() if len(a)>w else (a**2).mean()
    return a*min(0.95/m,0.2/np.sqrt(p))
def build(e):
    name,cat,prog,fi,fn,mx,sec=e
    zs=[z for z in s.zones(0,prog) if z['vel'][0]<=90<=z['vel'][1] and fi in z['inst'] and fn in z['name']]
    g={}
    for z in zs: g.setdefault((z['root']-z['cents']/100 if abs(z['cents'])<1100 else z['root']-z['cents']/100, z['name'].rstrip(')LRlr').rstrip('(-')),[]).append(z)
    items=sorted(g.items(),key=lambda k:k[0][0]); out=[]
    for (root,_),zz in items:
        if out and root-out[-1][0]<1.5: continue
        out.append((root,zz))
    while len(out)>mx:   # drop the zone whose neighbours are closest
        i=min(range(1,len(out)-1),key=lambda i:out[i+1][0]-out[i-1][0]); out.pop(i)
    res=[]
    for root,zz in out:
        z=zz[0]; r=next((q for q in zz if q['pan']>0 and q['name']!=z['name']),None); l=next((q for q in zz if q['pan']<0),z)
        chans=[l,r] if r and l is not r else [z]
        n=min(len(s.data(c['h'])) for c in chans)
        a=np.stack([s.data(c['h'])[:n] for c in chans],1).copy(); sr=z['h'][5]; lo=chans[0]['ls']; hi=min(chans[0]['le'],n)
        root2=root
        if sec:
            m=int(sec*sr)
            if n<m and z['loop']:
                idx=np.arange(m); w=idx>=hi; idx[w]=lo+(idx[w]-lo)%(hi-lo); a=a[idx]
            q=z['gens']; sg=lambda v:v-65536 if v>32767 else v
            dec=2**(sg(q.get(36,-12000))/1200); sus=min(q.get(37,0),1000)/10
            if z['loop'] and sus>5:
                t=np.arange(len(a))/sr; a=a*(10**(-np.minimum(t*100/max(dec,.01),sus)/20))[:,None]
            else: dec=-1
            a=a[:m]; pk=np.abs(a).max(); 
            nz=np.nonzero(np.abs(a).max(axis=1)>pk*0.0008)[0]; a=a[:nz[-1]+1]
            f=min(len(a),int(max(.05,sec*.25)*sr)); a[-f:]*=(np.cos(np.linspace(0,np.pi,f))*.5+.5)[:,None]
            L0,L1=-1,-1
        else:
            dec=0; a=a[:hi]; L0,L1=lo,hi
        a=norm(a); b=io.BytesIO(); sf.write(b,np.clip(a,-1,1),sr,format='OGG',subtype='VORBIS',compression_level=0.28)
        b.seek(0); d,_=sf.read(b); assert len(d)==len(a),(name,len(d),len(a))
        res.append((root2,L0,L1,b.getvalue(),a.shape,sr,dec))
    return name,cat,res
with ThreadPoolExecutor(4) as ex: R=list(ex.map(build,L))
blob=b''; head=b''
for name,cat,res in R:
    head+=struct.pack('<32s16sI',name.encode(),cat.encode(),len(res))
    for root,a,b,d,sh,sr,dec in res: head+=struct.pack('<fiiII',root,a,b,len(blob),len(d)); blob+=d
    print(name,len(res),[round(r[0],1) for r in res],'%dch'%res[0][4][1],'len',[round(r[4][0]/r[5],1) for r in res],'dec',round(res[0][6],1),'%.2fMB'%(sum(len(r[3]) for r in res)/1e6))
out=b'PLYR'+struct.pack('<II',len(R),len(head))+head+blob
open(sys.argv[1],'wb').write(out); print(len(out)/1e6,'MB')
