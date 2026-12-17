"""Source-only canonical NPC terrain/animation census; never imports Unreal or changes assets."""
from pathlib import Path
import argparse
import hashlib
import importlib.util
import json
import re
import struct


def main():
 p=argparse.ArgumentParser();p.add_argument('--output',type=Path,default=Path('Saved/AgentWork/Roadmap-NPCTerrain-SourceCensus.json'));a=p.parse_args()
 root=next(p for p in Path(__file__).resolve().parents if (p/'UnrealAA.uproject').exists());original=root/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor';exe=original/'Exe'
 spec=importlib.util.spec_from_file_location('source_reference',root/'scripts/source_native_lighting_reference.py');ref=importlib.util.module_from_spec(spec);spec.loader.exec_module(ref)
 inputs={}
 def read(path):
  b=path.read_bytes();inputs[path.relative_to(root).as_posix()]=hashlib.sha256(b).hexdigest();return b
 ani=read(exe/'MAP.ANI');walls,sides,sectors,initial=struct.unpack_from('<4H',ani)
 assert walls==0 and sides==6 and sectors==24 and initial==0
 assert len(ani)==24+walls*16+sides*42+sectors*66
 states=[]
 for state in range(sectors):
  offset=24+walls*16+sides*42+state*66;f=struct.unpack_from('<23H',ani,offset+20)
  states.append(dict(state=state,flow_x=struct.unpack('<h',struct.pack('<H',f[5]))[0],flow_y=struct.unpack('<h',struct.pack('<H',f[6]))[0],z_flow_unchanged=f[7]==0x8000,gravity_unchanged=f[8]==0xffff,next_state=f[22]))
 assert all(s['z_flow_unchanged'] and s['gravity_unchanged'] for s in states)
 io=read(original/'Source/3D_IO.C').decode('latin1');assert re.search(r'(?m)^\s*//\s*ILoadSectorInfo\(newname\)',io)
 # Parse every original object definition from the same authoritative index used
 # by the cooked shared descriptor refresh, including zero-valued move flags.
 obj=original/'Resources/ArtFinal/OBJS';rows=[]
 for line in read(obj/'OBJS.FL').decode('latin1').splitlines():
  f=line.split()
  if len(f)<2 or not f[1].isdigit() or not f[0].lower().endswith('.res'):continue
  path=Path(f[0].replace('\\','/'));resource=path.parent.as_posix().upper();name='DEAD' if resource=='DEAD01' else path.stem.upper();header=obj/resource/(name+'.INF')
  values=[]
  for line in read(header).decode('latin1').splitlines():
   value=line.split(';')[0].strip()
   if not value:continue
   assert re.fullmatch(r'[+-]?\d+',value),(header,value)
   values.append(int(value))
   if len(values)==8:break
  assert len(values)==8 and 0<=values[1]<=65535 and 0<=values[2]<=65535 and 0<=values[7]<=65535
  rows.append(dict(type=int(f[1]),radius=values[1],attributes=values[2],move_attributes=values[7],does_not_flow=bool(values[7]&0x4000),header=header.relative_to(original/'Resources/ArtFinal').as_posix()))
 assert len(rows)==542 and len({r['type'] for r in rows})==542
 maps=[]
 for name in ref.campaign(exe):
  raw=read(exe/(name+'.MAP'));_,lumps=ref.original(exe/(name+'.MAP'))
  things=list(struct.iter_unpack('<hhHHH',lumps['THINGS']));flow=[dict(thing=i,type=t[3],direction=t[2]) for i,t in enumerate(things) if 1523<=t[3]<=1525]
  assert all(f['direction']<8 for f in flow)
  maps.append(dict(map=name,flow_markers=flow,sector_count=len(lumps['SECTORS'])//26))
 for q in range(7):read(exe/f'MAPDESC/QUEST{q}.INI')
 sec=[]
 for path in sorted(original.rglob('*.SEC')):
  text=read(path).decode('latin1');sec.append(dict(path=path.relative_to(original).as_posix(),text=text,canonical_name=path.stem in {m['map'] for m in maps}))
 report=dict(passed=True,scope='Independent source-only corpus census; no Unreal build/run or saved-asset verification.',canonical_map_count=len(maps),wall_animation_states=walls,damaging_wall_animation_states=0,side_animation_states=sides,sector_animation_states=states,all_authored_z_flow_and_gravity_unchanged=True,optional_sec_loader_call_disabled=True,optional_sec_files=sec,object_descriptor_count=len(rows),object_descriptors=rows,maps=maps,inputs_sha256=inputs,interpretation='All supplied MAP.ANI states retain default gravity and z-flow and define no wall animation states, so these dormant adapters have no authored canonical campaign case. Actual nonzero XY flow markers and original movement flags still require NPC runtime physics integration. Native continuous motion, not bit-for-bit fixed-point stepping, is the accepted target.')
 assert not a.output.exists(),'Immutable census output already exists'
 a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(dict(passed=True,maps=len(maps),flow_markers=sum(len(m['flow_markers']) for m in maps),descriptors=len(rows),wall_states=walls,output=str(a.output))))
if __name__=='__main__':main()
