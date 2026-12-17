"""Read-only supplied-original census. Writes reports only under Saved/AgentWork."""
from pathlib import Path
import argparse,collections,hashlib,io,json,re,struct,zipfile,subprocess
TEXTURES={'MARBGRAY','AASHITTY','MARBLE1','ASHWALL2','STARTAN3','BLOOD3','CEIL3_2','FLOOR4_8'}
SOUNDS={5,15,1508,1510,1514,1036,9032}
WANTED=TEXTURES|{'MSG00012','TITLE'}
def sha(b):return hashlib.sha1(b).hexdigest().upper()
def wanted(name):
 s=Path(name.replace('\\','/')).stem.strip().upper()
 if s in WANTED:return True
 m=re.fullmatch(r'(?:SND#|SOUND|SND)?0*(\d+)',s)
 return bool(m and int(m[1]) in SOUNDS and Path(name).suffix.lower() in {'.wav','.voc','.raw','.snd','.pcm'})
def res(b):
 # Nested RES headers retain absolute offsets into their containing archive.
 out=[];visited=set()
 def walk(header,prefix,depth):
  if depth>16 or header in visited or header+14>len(b) or b[header:header+4]!=b'Res!':return
  visited.add(header);_,at,size,n=struct.unpack_from('<IIIH',b,header)
  if size!=n*39 or at+size>len(b):return
  for i in range(n):
   e=at+i*39;name=b[e+4:e+18].split(b'\0')[0].decode('ascii','replace').strip();off,length=struct.unpack_from('<II',b,e+18)
   if off+length>len(b):continue
   full=prefix+name
   if b[e+28]&0xf0:walk(off,full+'/',depth+1)
   else:out.append((full,b[off:off+length]))
 walk(0,'',0);return out
def wad(b):
 if len(b)<12 or b[:4] not in {b'IWAD',b'PWAD'}:return []
 n,at=struct.unpack_from('<II',b,4)
 if n>100000 or at+n*16>len(b):return []
 out=[]
 for i in range(n):
  off,length,name=struct.unpack_from('<II8s',b,at+i*16);name=name.split(b'\0')[0].decode('ascii','replace')
  if off+length<=len(b):out.append((name,b[off:off+length]))
 return out
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--inventory',default='Saved/AgentWork/December17-asset-inventory.json');ap.add_argument('--out',default='Saved/AgentWork/December17-original-candidates.json');args=ap.parse_args()
 inv=json.loads(Path(args.inventory).read_text());seen=set();matches=[];archives=[];failures=[];count=collections.Counter()
 def entry(origin,name,b,kind):
  s=Path((name or origin).replace('\\','/')).stem.strip().upper();m=re.fullmatch(r'snd#0*(\d+)',name.strip(),re.I)
  ismatch=s in WANTED or (m and int(m[1]) in SOUNDS)
  if ismatch:matches.append({'origin':origin,'entry':name,'kind':kind,'bytes':len(b),'sha1':sha(b),'magic_hex':b[:24].hex()})
 def inspect(origin,b,ext):
  digest=sha(b)
  if digest in seen:return
  seen.add(digest)
  rows=res(b) if ext=='.res' else wad(b) if ext=='.wad' else []
  if rows:
   archives.append({'origin':origin,'bytes':len(b),'sha1':digest,'entries':len(rows),'kind':ext})
   for name,payload in rows:entry(origin,name,payload,'resource' if ext=='.res' else 'wad_lump')
   if ext=='.wad':
    table={n:d for n,d in rows}
    for lump in ('TEXTURE1','TEXTURE2'):
     data=table.get(lump,b'')
     if len(data)<4:continue
     n=struct.unpack_from('<I',data)[0]
     if n>100000 or 4+4*n>len(data):continue
     for i in range(n):
      at=struct.unpack_from('<I',data,4+i*4)[0]
      if at+22>len(data):continue
      name=data[at:at+8].split(b'\0')[0].decode('ascii','replace');pc=struct.unpack_from('<H',data,at+20)[0]
      if name in TEXTURES:entry(origin,lump+'/'+name,data[at:at+22+pc*10],'wad_texture_definition')
 for row in inv['archives']:
  p=Path(row['path']);ext=p.suffix.lower();count[ext]+=1
  try:
   if ext in {'.res','.wad'}:inspect(str(p),p.read_bytes(),ext)
   elif ext=='.zip':
    with zipfile.ZipFile(p) as z:
     for info in z.infolist():
      name=info.filename
      if info.is_dir():continue
      suffix=Path(name).suffix.lower()
      if wanted(name):entry(str(p),name,z.read(info),'zip_named_candidate')
      if suffix in {'.res','.wad'} and info.file_size<64*1024*1024:
       try:payload=z.read(info)
       except NotImplementedError:payload=subprocess.check_output(['C:/Program Files/7-Zip/7z.exe','x','-so',str(p),name],stderr=subprocess.DEVNULL)
       inspect(str(p)+'!'+name,payload,suffix)
   elif ext=='.7z':
    seven=Path('C:/Program Files/7-Zip/7z.exe')
    text=subprocess.check_output([str(seven),'l','-slt',str(p)],text=True,errors='replace')
    for name in re.findall(r'^Path = (.+)$',text,re.M):
     if name==str(p):continue
     if wanted(name):entry(str(p),name,subprocess.check_output([str(seven),'x','-so',str(p),name]),'7z_named_candidate')
  except Exception as e:failures.append({'path':str(p),'error':str(e)})
 for name in inv.get('named_candidates',[]):
  p=Path(name)
  if wanted(p.name):entry(str(p),'',p.read_bytes(),'loose_named_original')
 result={'scope':'Supplied G AAPRG and bundled original resource bytes; no native launch, playback, asset import or replacement generation. Archive directory matches are candidates until verified against source format/palette/identity.','textures_requested':sorted(TEXTURES),'sounds_requested':sorted(SOUNDS),'scanned_archive_counts':dict(count),'unique_res_wad_archives':archives,'matches':matches,'failures':failures}
 Path(args.out).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'matches':len(matches),'unique_archives':len(archives),'failures':len(failures),'out':args.out}));print('\n'.join(str(x) for x in matches[:25]))
if __name__=='__main__':main()
