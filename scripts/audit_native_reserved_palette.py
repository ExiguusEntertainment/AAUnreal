"""Read original CPC/PICS index usage; never read RGB back or modify source assets."""
from pathlib import Path
import argparse, collections, hashlib, json, struct

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--output',default='Saved/ReviewArtifacts/ReservedPaletteSourceCensus.json');args=parser.parse_args()
    root=Path(__file__).resolve().parents[1]/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal'
    classes={'static_reserved':[224,225,255],'red_cycle':list(range(226,234)),'random_flicker':list(range(234,244)),'sparks':list(range(244,247)),'channel_glow':list(range(247,255))}
    records=[];bad=[];variants={}
    for f in sorted((root/'COLORIZE').glob('COLORT*')):
        b=f.read_bytes()
        if len(b)==256:variants[f.name]=b
    for f in sorted((root/'OBJS').rglob('*')):
        if f.suffix.lower()!='.cpc':continue
        b=f.read_bytes()
        try:
            h,w=struct.unpack_from('<HH',b)
            assert 0<w<=4096 and 0<h<=256 and len(b)>=4+w*4
            c=collections.Counter({0:w*h})
            for x in range(w):
                off,t,bot=struct.unpack_from('<HBB',b,4+x*4)
                if t==bot==255:continue
                assert t<=bot<h and off>=4+w*4 and off+bot-t<len(b)
                n=bot-t+1;c[0]-=n;c.update(b[off:off+n])
            records.append({'source':f.relative_to(root).as_posix(),'kind':'sprite','size':[w,h],'pixels':w*h,'indices':dict(sorted(c.items()))})
        except (AssertionError,struct.error):bad.append(f.relative_to(root).as_posix())
    b=(root/'PICS.RES').read_bytes();magic,index,size,n=struct.unpack_from('<IIIH',b)
    assert magic==0x21736552 and size==n*39 and index+size<=len(b)
    for i in range(n):
        e=index+i*39;name=b[e+4:e+18].split(bytes([0]))[0].decode('ascii','replace');o,l=struct.unpack_from('<II',b,e+18)
        if b[e+28]&0xf0:continue
        raw=b[o:o+l]
        try:
            h,w=struct.unpack_from('<HH',raw);assert 0<w<=4096 and 0<h<=4096
            at=0;rows=[]
            for mip in range(5):
                header_h,header_w=struct.unpack_from('<HH',raw,at);assert (header_w,header_h)==(w,h)
                ww,hh=w>>mip,h>>mip
                a=raw[at+4:at+4+ww*hh];assert len(a)==ww*hh;at+=4+ww*hh
                rows.append({'size':[ww,hh],'pixels':len(a),'indices':dict(sorted(collections.Counter(a).items()))})
            assert at==l
            records.append({'source':'PICS.RES/'+name,'kind':'surface','mips':rows})
        except (AssertionError,struct.error):pass
    summary={}
    for kind in ('sprite','surface'):
        rr=[r for r in records if r['kind']==kind];counts=collections.Counter();affected=0
        for r in rr:
            mips=[r] if kind=='sprite' else r['mips'];affected+=any(any(int(k)>=224 and v for k,v in m['indices'].items()) for m in mips)
            for m in mips:counts.update(m['indices'])
        summary[kind]={'resources':len(rr),'with_reserved':affected,'reserved_pixels':sum(v for k,v in counts.items() if k>=224),'index_pixels':{k:counts[k] for k in range(224,256)},'class_pixels':{k:sum(counts[x] for x in v) for k,v in classes.items()}}
    # Potential table effects are reported separately, never claimed to be bound/native asset counts.
    original=collections.Counter()
    for r in records:
        if r['kind']=='sprite':original.update(r['indices'])
    mapped={}
    for name,table in variants.items():
        c=collections.Counter()
        for index,count in original.items():
            if index:c[table[index]]+=count
        mapped[name]={'table_sha1':hashlib.sha1(table).hexdigest(),'class_pixels':{k:sum(c[x] for x in v) for k,v in classes.items()},'moves_ordinary_to_reserved':[i for i in range(1,224) if table[i]>=224],'moves_reserved_to_ordinary':[i for i in range(224,256) if table[i]<224]}
    shade=(root/'MDAT/PALINDEX.DAT').read_bytes()
    identity=[i for i in range(224,256) if all(shade[row*256+i]==i for row in range(64))]
    report={'scope':'All original CPC source frames and all five authored PICS levels, without remapping. Potential COLORIZE table totals are separate and do not claim actual binding counts.','classification':classes,'shade_exempt_identity_indices':identity,'summary':summary,'potential_variant_tables':mapped,'malformed_cpc':bad,'resources':records}
    out=Path(args.output);out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps(report,indent=2));print(json.dumps(summary));print(f'Malformed CPC: {len(bad)}. Report: {out}')
if __name__=='__main__':main()
