#!/usr/bin/env python3
"""Preserve two actual failed earned L73 diagnostics; no whole-route acceptance."""
import gzip,hashlib,importlib.util,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
spec=importlib.util.spec_from_file_location('parser',ROOT/'Saved/AgentWork/verify_earned_paladin_l73_expiry03.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def sha(b):return hashlib.sha256(b).hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
for suffix,editor in [('01',77),('02',78)]:
 name='EarnedPaladinL73Expiry'+suffix;proof=BASE/name;output=proof/'FailureSummary.json'
 assert not output.exists(),output
 invpath=proof/'Invocation.json';exitpath=proof/'ProcessExit.json';inv=read(invpath);exit=read(exitpath)
 assert exit['observedExitCode']==0 and exit['timedOut'] is False and exit['originalSavesPreserved'] is True
 snapshot_path=BASE/f'Editor{editor}-SourceInputs.json';snapshot=read(snapshot_path)
 assert inv['moduleSha256'].lower()==snapshot['modules']['AAOriginal'].lower()
 protected=inv['originalSaveHashes'];before={Path(x['Path']).name:x['Hash'].lower() for x in protected}
 for x in protected:assert sha(Path(x['Path']).read_bytes())==x['Hash'].lower(),x['Path']
 profile=Path(inv['profile']);saves=profile/'Saved/SaveGames'
 loaded=saves/(m.ALIAS+'.sav');assert sha(loaded.read_bytes())==m.PIN==inv['loadedAliasInitialSha256'].lower()
 log=ROOT/f'Saved/Logs/SinglePlayer-20261217-{name}.log';raw=log.read_bytes();text=raw.decode('utf-8-sig')
 marker='Verified L73 flight expires before the rolling boulder lane.'
 assert marker in text
 errors=re.findall(r'Native WAD walk review failed[^\r\n]*',text)
 assert len(errors)==1 and 'point 89' in errors[0] and 'action 25' in errors[0]
 assert text.index(marker)<text.index(errors[0])
 assert 'Verified campaign quest 5 turn-in:' not in text
 progress_path=proof/'ReviewProgress.json';progress=read(progress_path)
 assert progress['map']=='L73' and progress['next_point']==89 and progress['health']>0
 logical_path=profile/'Saved/LogicalCampaignViewport.json';logical=read(logical_path)
 assert logical['error']=='' and logical['original_viewport_restored'] is True and logical['rhi_initializations']==0
 old=[]
 for f in saves.glob('NativeWadProgress_*.sav'):
  data=f.read_bytes();h=sha(data);state=m.TaggedSave(data).state()
  copied=f.name in before and h==before[f.name]
  old.append({'file':f.name,'sha256':h,'copiedFromProtectedOriginalUnchanged':copied,'decodedMap':state['map'],'decodedClass':state['class'],'decodedLevel':state['level'],'decodedXP':state['xp'],'currentL73Evidence':state['map']=='/Game/Maps/L73' and not copied})
 wrong=[x for x in old if x['copiedFromProtectedOriginalUnchanged'] and x['decodedMap']=='/Game/Maps/L60']
 assert wrong,'Expected copied old L60 alias qualification missing'
 probes=[line for line in text.splitlines() if 'L73 door18 approach probe:' in line and 'body NativeWadGuardian_32/CollisionCylinder' in line]
 if suffix=='02':assert probes,'Actual second-run capsule blocker probe missing'
 inputs=[(log,'Failure-NativeLog.log.gz'),(invpath,'Failure-Invocation.json.gz'),(exitpath,'Failure-ProcessExit.json.gz'),(progress_path,'Failure-ReviewProgress.json.gz'),(logical_path,'Failure-LogicalCampaignViewport.json.gz'),(snapshot_path,f'Failure-Editor{editor}-SourceInputs.json.gz'),(loaded,'Failure-LoadedAllPotions.sav.gz')]
 for f in (proof/'LoadedSource').glob('*'):
  if f.is_file():
   relative=m.SOURCE if f.name=='NativeWadGameplayReview.cpp' else m.LOGICAL_SOURCE
   assert sha(f.read_bytes())==snapshot['files'][relative].lower()
   inputs.append((f,'Failure-LoadedSource-'+f.name+'.gz'))
 for x in wrong:inputs.append((saves/x['file'],'Failure-COPIED-OLD-L60-'+x['file']+'.gz'))
 assert all(not(proof/n).exists() for _,n in inputs)
 files=[]
 for f,n in inputs:
  data=f.read_bytes();gz=gzip.compress(data,mtime=0)
  with(proof/n).open('xb') as o:o.write(gz)
  files.append({'source':str(f),'archive':n,'sha256':sha(data),'archiveSha256':sha(gz),'bytes':len(data)})
 result={'schema':1,'passed':False,'complete':False,'nativeSemanticFailure':True,'scope':'Failed earned L73 continuation. Scoped survival of the original flight-expiry goal is evidenced, but later Door18 failure prevents Q5/whole-route/fresh acceptance.',
  'nativeExitCode':0,'originalSavesPreserved':True,'loadedSourceSha256':m.PIN,'recordedLoadedModuleSha256':inv['moduleSha256'].lower(),'sourceSnapshotSha256':sha(snapshot_path.read_bytes()),
  'failure':errors[0],'lastActualProgress':progress,'flightExpirySurvival':{'verified':True,'nativeMarker':marker,'successfulSpiritShieldCasts':text.count('LogTemp: Display: Cast Spirit Shield for 1000 mana.'),'ownedHealingUseLines':[line for line in text.splitlines() if re.search(r'Used WAD item (800|801|802)\.',line)],'qualification':'Actual original FlightEnded goal completed before subsequent failure. No continuously sampled airborne ward timeline or lethal-actor attribution is inferred.'},
  'doorBlockerProbe':probes[-1] if probes else None,
  'staleCopiedProgressAliases':old,'staleAliasQualification':'The copied progress alias decodes as old L60 level3 XP59513 and is unchanged from protected source. It is NOT a fresh L73 stall save and cannot establish live Door18 actor positions/heights. Only actual native logs/telemetry are used here.',
  'wholeQ5Accepted':False,'freshCampaignClaimed':False,'files':files}
 with output.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2);f.write('\n')
 print(json.dumps({'name':name,'passed':False,'flightExpirySurvived':True,'failurePoint':89,'archives':len(files),'copiedOldL60Aliases':len(wrong)}))
