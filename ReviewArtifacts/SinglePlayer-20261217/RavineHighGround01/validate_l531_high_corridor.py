from pathlib import Path
import struct,math,json,hashlib
p=Path('Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/L531.MAP');raw=p.read_bytes();n,o=struct.unpack_from('<II',raw,4);lumps={}
for i in range(n):
 off,z,name=struct.unpack_from('<II8s',raw,o+i*16);lumps[name.rstrip(b'\0').decode()]=raw[off:off+z]
v=list(struct.iter_unpack('<hh',lumps['VERTEXES']));s=list(struct.iter_unpack('<hh8s8s8sH',lumps['SIDEDEFS']));ls=list(struct.iter_unpack('<HHHHHHH',lumps['LINEDEFS']))
boundaries=[]
for i,l in enumerate(ls):
 f=s[l[5]][-1] if l[5]!=65535 else None;b=s[l[6]][-1] if l[6]!=65535 else None
 if (f==14)!=(b==14):boundaries.append((v[l[0]],v[l[1]],i,b if f==14 else f))
def contains(p):
 x,y=p;inside=False
 for a,b,_,_ in boundaries:
  if (a[1]>y)!=(b[1]>y) and x<(b[0]-a[0])*(y-a[1])/(b[1]-a[1])+a[0]:inside=not inside
 return inside
def pd(p,a,b):
 dx,dy=b[0]-a[0],b[1]-a[1];t=max(0,min(1,((p[0]-a[0])*dx+(p[1]-a[1])*dy)/(dx*dx+dy*dy)))
 return math.hypot(p[0]-a[0]-t*dx,p[1]-a[1]-t*dy)
def cross(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
def sd(a,b,c,d):
 if cross(a,b,c)*cross(a,b,d)<0 and cross(c,d,a)*cross(c,d,b)<0:return 0.
 return min(pd(a,c,d),pd(b,c,d),pd(c,a,b),pd(d,a,b))
routes={'old':[(1260,1094),(720,2008),(720,2288),(560,2360)],
 'candidate':[(1260,1094),(1040,1440),(832,1760),(680,1880),(660,2288),(580,2360),(600,2480)]}
result={'map_sha256':hashlib.sha256(raw).hexdigest(),'sector':14,'floor':128,'required_margin':22,'routes':{}}
for name,route in routes.items():
 rows=[]
 for a,b in zip(route,route[1:]):
  clearance=sorted((sd(a,b,c,d),i,other) for c,d,i,other in boundaries)
  points=[(a[0]+(b[0]-a[0])*i/1000,a[1]+(b[1]-a[1])*i/1000) for i in range(1001)]
  row={'from':a,'to':b,'all_center_samples_inside':all(contains(p) for p in points),'minimum_boundary_clearance':clearance[0][0],'limiting_line':clearance[0][1],'neighbor':clearance[0][2]}
  row['capsule_and_arrival_corridor_safe']=row['all_center_samples_inside'] and clearance[0][0]>=22
  rows.append(row);print(name,row)
 result['routes'][name]=rows
print('Nearby source objects:')
art=Path('Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/OBJS')
catalog={}
for line in (art/'OBJS.FL').read_text(errors='replace').splitlines():
 words=line.split()
 if len(words)<2 or not words[1].isdigit():continue
 resource=words[0].replace('\\','/');base=Path(resource).stem
 header=art/Path(resource).parent/(base+'.INF')
 if not header.exists():continue
 values=[]
 for rawline in header.read_text(errors='replace').splitlines():
  value=rawline.split(';')[0].strip()
  if not value:continue
  try:values.append(int(value))
  except ValueError:break
  if len(values)==8:break
 if len(values)==8:catalog[int(words[1])]=(resource,values[1],values[2])
static=[]
for i,t in enumerate(struct.iter_unpack('<hhHHH',lumps['THINGS'])):
 distance=min(pd(t[:2],a,b) for a,b in zip(routes['candidate'],routes['candidate'][1:]))
 if distance<100:print(i,t,round(distance,3),catalog.get(t[3]))
 descriptor=catalog.get(t[3]);base=t[3]&4095
 if descriptor and not descriptor[2]&1 and not(1000<=base<=1037 or 3000<=base<=3003):
  resource,radius,attrs=descriptor;required=radius*math.sqrt(2)+22
  static.append({'thing':i,'type':t[3],'resource':resource,'source_radius':radius,'attributes':attrs,
   'minimum_center_distance':distance,'conservative_square_obstacle_plus_capsule_arrival':required,'clear':distance>=required})
result['static_scenery']=static
result['all_static_scenery_clear']=all(r['clear'] for r in static)
result['candidate_source_corridor_passed']=all(r['capsule_and_arrival_corridor_safe'] for r in result['routes']['candidate']) and result['all_static_scenery_clear']
result['scope']='Exact original polygon/segment and conservative static scenery footprint census, not a native physics or dynamic enemy-clearance pass. Ordinary combat remains required.'
Path('Saved/AgentWork/L531-HighGround-Corridor.json').write_text(json.dumps(result,indent=2))
assert result['candidate_source_corridor_passed'],[r for r in static if not r['clear']]
