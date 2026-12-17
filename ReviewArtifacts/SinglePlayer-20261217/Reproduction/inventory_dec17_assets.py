"""Inventory only: original supplied sources and AAPRG archives, no content mutation."""
from pathlib import Path
import os,json,re,collections
ROOT=next(p for p in Path(__file__).resolve().parents if (p/'UnrealAA.uproject').exists())
roots=[Path('G:/lshields/Projects/AAPRG'),ROOT/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor']
wanted={'MARBGRAY','AASHITTY','MARBLE1','ASHWALL2','STARTAN3','BLOOD3','CEIL3_2','FLOOR4_8','MSG00012','TITLE','MELODIC','DRUM','L1'}
found=[];archives=[];counts=collections.Counter()
for root in roots:
 for folder,dirs,files in os.walk(root):
  dirs[:]=[d for d in dirs if d.lower() not in {'.git','node_modules','intermediate'}]
  for f in files:
   p=Path(folder)/f;counts[p.suffix.lower()]+=1;stem=p.stem.strip().upper();m=re.fullmatch(r'(?:SND#|SOUND|SND)?0*(\d+)',stem)
   if stem in wanted or (m and int(m[1]) in {5,15,1508,1510,1514,1036,9032} and p.suffix.lower() in {'.wav','.voc','.raw','.snd','.pcm'}) or any(n in f.upper() for n in ('SOUNDS.RES','PICS.RES','SAMPLE.RES')):found.append(str(p))
   if p.suffix.lower() in {'.zip','.res','.wad','.pk3','.7z','.rar','.bnk','.hmi','.mid'}:archives.append({'path':str(p),'bytes':p.stat().st_size})
out=ROOT/'Saved/AgentWork/December17-asset-inventory.json';out.write_text(json.dumps({'roots':[str(r) for r in roots],'named_candidates':found,'archives':archives,'extension_counts':dict(counts)},indent=2)+'\n');print(out,'archives',len(archives),'named',len(found))
