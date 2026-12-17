"""Original route/color byte audit. No Unreal, image edits or asset writes."""
from pathlib import Path
from collections import Counter
import hashlib,json,struct
from PIL import Image
ROOT=next(p for p in Path(__file__).resolve().parents if (p/'UnrealAA.uproject').exists());SRC=ROOT/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor';ART=SRC/'Resources/ArtFinal';PNG=Path('G:/lshields/Projects/AAPRG/LatestAssets/A&A Assets/textures')
def sha(b):return hashlib.sha1(b).hexdigest().upper()
def lumps(b):
 n,at=struct.unpack_from('<II',b,4);out={}
 for i in range(n):
  off,size,name=struct.unpack_from('<II8s',b,at+i*16);out[name.rstrip(b'\0').decode()]=b[off:off+size]
 return out
b=(ART/'PICS.RES').read_bytes();_,at,_,n=struct.unpack_from('<IIIH',b);pics={}
for i in range(n):
 e=at+i*39;name=b[e+4:e+18].split(b'\0')[0].decode();off,size=struct.unpack_from('<II',b,e+18)
 if not b[e+28]&0xf0:pics[name]=b[off:off+size]
game=(ART/'GAME.PAL').read_bytes();view=(ART/'VIEW00.PAL').read_bytes();palette=[tuple((v&63)*255//63 for v in (view if i<224 else game)[i*3:i*3+3]) for i in range(256)]
colors=[]
for name in ['FART3','GRASS','GRASS2']:
 raw=pics[name];h,w=struct.unpack_from('<HH',raw);indices=bytes(raw[4+x*h+y] for y in range(h) for x in range(w))
 colors.append({'name':name,'size':[w,h],'source_sha1':sha(raw),'native_standard_palette_dominant_rgb':Counter(palette[i] for i in indices).most_common(8)})
raw=(ART/'BACKDROP/2BACK01.PIC').read_bytes();w,h=struct.unpack_from('<HH',raw);colors.append({'name':'2BACK01.PIC','size':[w,h],'source_sha1':sha(raw),'native_standard_palette_dominant_rgb':Counter(palette[i] for i in raw[4:]).most_common(8)})
maps=[]
for name in ['L30','L301','L531']:
 p=SRC/'Exe'/(name+'.MAP');b=p.read_bytes();ls=lumps(b);sides=[];tex=Counter()
 for i in range(len(ls['SIDEDEFS'])//30):
  row=ls['SIDEDEFS'][i*30:(i+1)*30];x,y=struct.unpack_from('<hh',row);names=[row[o:o+8].rstrip(b'\0').decode() for o in [4,12,20]];tex.update(n for n in names if n!='-')
  if x or y:sides.append({'side':i,'x':x,'y':y,'textures':names})
 things=Counter(struct.unpack_from('<H',ls['THINGS'],i+6)[0] for i in range(0,len(ls['THINGS']),10));info=(SRC/'Exe'/(name+'.I')).read_text().split()
 maps.append({'map':name,'map_sha1':sha(b),'music':info[0],'backdrop':info[1],'special_flag':int(info[2]) if len(info)>2 else 0,'sidedef_texture_counts':dict(tex),'nonzero_offset_sides':sides,'surface_environment_markers':{str(k):v for k,v in things.items() if k in [1505,1506,1543,1521,1523,1524,1525,1537,1538,1539,1540,1541,1542]}})
pngs=[]
for p in sorted(PNG.glob('*.png')):
 raw=p.read_bytes();row={'file':p.name,'sha1':sha(raw),'bytes':len(raw)}
 try:
  im=Image.open(p);im.verify();im=Image.open(p);im.load();row.update({'valid':True,'mode':im.mode,'size':list(im.size)})
 except Exception as e:row.update({'valid':False,'error':str(e)})
 pngs.append(row)
report={'scope':'Byte-backed source facts for December17 visual route; no new rendered pass claimed. Native RGB lighting and dynamic palette approximations remain accepted.','maps':maps,'reference_art':colors,'png_backup_count':len(pngs),'png_backup_valid':sum(r['valid'] for r in pngs),'png_backup_invalid':[r for r in pngs if not r['valid']],'png_backups':pngs,'findings':['L301 and L531 explicitly name purple/magenta 2BACK01.PIC; do not replace it with a guessed blue sky.','L301 cliffs use FART3 (78 sidedef slots), whose source standard-palette colors are brown/gray, not magenta. A magenta FINAL cliff therefore needs albedo-versus-native-lighting isolation rather than changing its original pixels.','L301 authored sidedef offsets are all zero; use L30 nonzero-offset strips for offset acceptance and L301 markers for scroll/current acceptance.','The .I special flag1 selects load-time day/night creature ownership. It is distinct from sky brightness/day-clock behavior.']}
out=ROOT/'Saved/AgentWork/December17-visual-source-audit.json';out.write_text(json.dumps(report,indent=2)+'\n');print(out,'PNG valid',report['png_backup_valid'],'of',len(pngs),'offset counts',[(r['map'],len(r['nonzero_offset_sides'])) for r in maps])
