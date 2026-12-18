from pathlib import Path
import struct
ns={};exec(Path('Saved/AgentWork/inspect_l44_elymas_geometry.py').read_text().split("print('NEAR THINGS')")[0].replace('L44.MAP','L60.MAP'),ns)
ids=set()
for p in [(2509,-960),(2448,-960),(2621,-944),(2645,-896),(2637,-288),(2653.566,-201.745)]:
 matches=[i for i,e in ns['edges'].items() if ns['contains'](p,e)];ids.update(matches)
 print('POINT',p,[(i,ns['sec'][i]) for i in matches])
for i,t in enumerate(ns['things']):
 if t[3] in [1505,1506,1543,1521,1523,1524,1525]:
  match=[s for s in ids if ns['contains'](t[:2],ns['edges'][s])]
  if match:
   print('MARKER',i,t,'sector',match)
   if t[3] in [1523,1524,1525]:
    raw=Path('Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAP.ANI').read_bytes()
    states,sides,sectors=struct.unpack_from('<HHH',raw)
    begin=24+16*states+42*sides;state=(t[3]-1523)*8+t[2]
    print('FLOW',state,struct.unpack_from('<hh',raw,begin+66*state+30))
