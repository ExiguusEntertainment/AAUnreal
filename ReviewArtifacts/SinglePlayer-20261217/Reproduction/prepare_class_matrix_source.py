"""Generate independent class acceptance data from original source, never native runtime tables."""
from pathlib import Path
import re,json,hashlib
ROOT=next(p for p in Path(__file__).resolve().parents if (p/'UnrealAA.uproject').exists());SRC=ROOT/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor';out=ROOT/'ReviewArtifacts/SinglePlayer-20261217/ClassMatrix';out.mkdir(parents=True,exist_ok=True)
classes=['CITIZEN','KNIGHT','MAGE','WARLOCK','PRIEST','ROGUE','ARCHER','SAILOR','PALADIN','MERCENARY','MAGICIAN']
def digest(p):return hashlib.sha1(p.read_bytes()).hexdigest().upper()
stats=(SRC/'Source/STATS.C').read_text();inv=(SRC/'Source/INVENTOR.C').read_text()
def table(name):
 text=stats.split(name+'[NUM_CLASSES][NUM_ATTRIBUTES]',1)[1].split(';',1)[0];return [[int(x) for x in re.findall(r'\d+',row)] for row in re.findall(r'\{([^{}]+)\}',text)]
bases=table('G_statsCharacterAttributes');growth=table('G_statsCharacterAdvancements');assert len(bases)==len(growth)==11
start=inv.index('T_void InventorySetDefaultInventoryForClass(T_void)');a=inv.index('{',start);j=a+1;depth=1
while depth:depth+=(inv[j]=='{')-(inv[j]=='}');j+=1
body=re.sub(r'/\*.*?\*/','',inv[a+1:j-1],flags=re.S);body=re.sub(r'//[^\n]*','',body);active=True;stack=[];clean=[]
for line in body.splitlines():
 if line.strip().startswith('#ifdef COMPILE_OPTION_SHAREWARE_DEMO'):stack.append(active);active=False
 elif line.strip().startswith('#endif'):active=stack.pop() if stack else active
 elif active:clean.append(line)
parts=re.split(r'case CLASS_(\w+)\s*:','\n'.join(clean));grants={parts[i]:parts[i+1] for i in range(1,len(parts),2)}
rows=[]
for i,name in enumerate(classes):
 block=grants[name];items={int(t):int(q) for t,q in re.findall(r'InventoryAddObjectToInventory\s*\(\s*INVENTORY_PLAYER\s*,\s*(\d+)\s*,\s*(\d+)\s*\)',block)}
 items[246]=1;items[351]=1;ammo=[0]*7
 for index,amount in re.findall(r'Effect\(\s*EFFECT_TAKE_AMMO\s*,\s*EFFECT_TRIGGER_NONE\s*,\s*(\d+)\s*,\s*(\d+)',block):ammo[int(index)]=int(amount)
 school='Mage' if name in {'MAGE','WARLOCK','MAGICIAN'} else 'Cleric' if name in {'PRIEST','PALADIN'} else 'Arcane'
 rune_types=list(range(300,309)) if school=='Mage' else list(range(309,318)) if school=='Cleric' else [300,301,302,303,309,310,311,312,313]
 weapons=[]
 for t in items:
  desc=SRC/'Resources/ArtFinal/INVDESC'/f'DES{t:05}.TXT'
  if desc.exists() and re.search(r'(?m)^TYPE\s*\nWEAPON\s*$',desc.read_text()):weapons.append(t)
 assert weapons
 refuse=201 if i in {2,10} else 28 if i==3 else 200 if i==4 else 204 if i==5 else 233
 rows.append({'class':i,'name':name.title(),'school':school,'base_attributes':bases[i],'advancement_weights':growth[i],'initial_health':(10+bases[i][5]//2)*100,'initial_mana':bases[i][2]*100,'fixed_item_counts':{str(t):q for t,q in items.items()},'random_food_count':5,'random_food_types':[19,243,244,245,247,248,249,251],'wallet_copper':400,'ammo':ammo,'first_ready_weapon':weapons[0],'refused_ready_probe':refuse,'rune_item_types':rune_types,'starter_owned_runes':[r+1 for r,t in enumerate(rune_types) if items.get(t,0)]})
paths=[SRC/'Source'/x for x in ['STATS.C','INVENTOR.C','BANNER.C','SPELLS.C']]+[SRC/'Resources/ArtFinal/INVDESC'/f'DES{t:05}.TXT' for t in [28,200,201,204,233]]
report={'scope':'Full-version original STATS/INVENTOR source snapshot, with shareware-only grants excluded. Expected data are independent of native rules/catalog. Probe grants and XP in the proposed integration test are declared controlled fixtures, never earned campaign claims.','source_files':{str(p.relative_to(ROOT)).replace('\\','/'):digest(p) for p in paths},'references':{'bases':'STATS.C G_statsCharacterAttributes','growth':'STATS.C G_statsCharacterAdvancements and level-up routine','vitals':'STATS.C StatsCalcClassStats','school':'STATS.C spell-system switch','starters':'INVENTOR.C InventorySetDefaultInventoryForClass','rune_grid':'BANNER/INVENTOR school-specific rune identities','refusal':'INVENTOR weapon proficiency plus DES00233 explicit Mage/Magician/Warlock useable list'},'classes':rows,'status':'pending native test execution'}
(out/'SourceExpected.json').write_text(json.dumps(report,indent=2)+'\n');print(out/'SourceExpected.json');print([(r['name'],r['first_ready_weapon'],r['starter_owned_runes']) for r in rows])
