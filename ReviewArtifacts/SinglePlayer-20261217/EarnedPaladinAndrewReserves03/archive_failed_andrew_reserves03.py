"""Archive actual failed AndrewReserves03 only; never invoke success verifier."""
from pathlib import Path
import gzip,hashlib,json,re

r=Path(__file__).resolve().parents[2]
proof=r/'ReviewArtifacts/SinglePlayer-20261217/EarnedPaladinAndrewReserves03'
invpath,exitpath=proof/'Invocation.json',proof/'ProcessExit.json'
inv=json.loads(invpath.read_text(encoding='utf-8-sig'))
exit=json.loads(exitpath.read_text(encoding='utf-8-sig'))
def need(ok,message):
 if not ok:raise ValueError(message)
def sha(raw):return hashlib.sha256(raw).hexdigest()
need(not(proof/'DiagnosticSummary.json').exists(),'Existing diagnostic must not be overwritten')
rows=inv['originalSaveHashes'];need(bool(rows),'Missing original hashes')
for row in rows:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Original changed: '+row['Path'])
profile=Path(inv['profile']);saves=profile/'Saved/SaveGames'
log=r/'Saved/Logs/SinglePlayer-20261217-EarnedPaladinAndrewReserves03.log'
raw=log.read_bytes();text=raw.decode('utf-8-sig')
need('Native WAD walk review failed at stage 0, point 138' in text,'Actual failure identity differs')
need('A missile from WAD Knight Thing 225 defeated the player for 300 raw damage.' in text,'Actual lethal provenance differs')
need('WAD player defeated at V(X=3146.98, Y=3067.04, Z=189.11) by 294 damage; poison 0, flight 0.00 seconds.' in text,'Actual resolved hit/pose differs')
need(exit.get('originalSavesPreserved') is True and exit.get('timedOut') is False,'Actual original protection/time record differs')
snapshot=r/'ReviewArtifacts/SinglePlayer-20261217/Editor70-SourceInputs.json'
snap=json.loads(snapshot.read_text(encoding='utf-8-sig'))
need(inv['moduleSha256'].lower()==snap['modules']['AAOriginal'].lower(),'Recorded Editor70 module differs')
paths=[(log,'NativeLog.log.gz'),(invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),
 (snapshot,'Editor70-SourceInputs.json.gz'),
 (r/'Saved/AgentWork/AndrewReserves03-L60-Protection-Audit.json','ProtectionAudit.json.gz'),
 (r/'Saved/AgentWork/L60-Reserves03-SourceAudit.txt','MapSourceAudit.txt.gz'),
 (r/'Saved/AgentWork/audit_l60_reserves03_source.py','MapSourceAudit-producer.py.gz')]
for name in ['ReviewProgress.json','LogicalCampaignViewport.json','Campaign-preparation.json']:
 p=proof/name
 if p.is_file():paths.append((p,name+'.gz'))
aliases=['NativeWadCampaignL20ReturnReview.sav','NativeWadCampaignL60Review.sav','NativeWadCampaignL60ReadyReview.sav','NativeWadCharacter0.sav']
for name in aliases:
 p=saves/name;need(p.is_file(),'Missing relevant actual alias '+name);paths.append((p,name+'.gz'))
progress=json.loads((proof/'ReviewProgress.json').read_text(encoding='utf-8-sig'))
for checkpoint in progress.get('stall_checkpoint_attempts',[]):
 p=Path(checkpoint['path'])
 if checkpoint.get('saved') is True and checkpoint.get('file_exists') is True and checkpoint['context'].startswith('L60|'):
  need(p.parent.resolve()==saves.resolve() and p.is_file(),'Unexpected checkpoint path')
  paths.append((p,p.name+'.gz'))
source=next(Path(row['Path']) for row in rows if Path(row['Path']).name=='NativeWadCampaignTown0Review.sav')
paths.append((source,'OriginalSource-Town0.sav.gz'))
need(len({name for _,name in paths})==len(paths),'Duplicate archive names')
need(all(not(proof/name).exists() for _,name in paths),'Archive already exists')
files=[]
for p,name in paths:
 data=p.read_bytes();compressed=gzip.compress(data,mtime=0)
 with(proof/name).open('xb') as stream:stream.write(compressed)
 files.append({'source':str(p),'archive':name,'bytes':len(data),'sha256':sha(data),'archiveSha256':sha(compressed)})
summary={'schema':1,'passed':False,'complete':False,'nativeSemanticFailure':True,
 'scope':'Failed earned Town0 Andrew preparation-to-return diagnostic; no successful quest return or fresh campaign acceptance.',
 'processExitCode':exit['observedExitCode'],'timedOut':False,'originalSavesPreserved':True,
 'recordedModuleSha256':inv['moduleSha256'].lower(),'moduleSnapshot':'Editor70-SourceInputs.json',
 'failure':{'map':'L60','point':138,'owner':'WAD Knight Thing 225','rawDamage':300,'resolvedHealthDamage':294,
 'position':[3146.98,3067.04,189.11],'poison':0,'damageMask':None,
 'provenanceLimit':'Lethal native log does not expose DamageMask. Script activity202/888 entries are not proof of their impact on this player.'},
 'lastActualTelemetry':{'utc':progress['utc'],'point':progress['next_point'],'health':progress['health'],'mana':progress['mana'],
 'food':progress['food'],'water':progress['water'],'inventory_types':progress['inventory_types']},
 'actualMilestones':['1060-copper source Store reserve basket paid','Original Rune5 pickup','Actual normal item362 use','Original L25 and L20 progression','Five-statue crossing completed','Checked exposed crossing return'],
 'lastSaveLimit':'Archived aliases/checkpoint are actual pre-defeat saves, not a fabricated post-death save. No Town1 successful return alias exists in this diagnostic.',
 'sourceProtectedHashCount':len(rows),'successVerifierExecuted':False,'files':files}
with(proof/'DiagnosticSummary.json').open('x',encoding='utf-8') as stream:json.dump(summary,stream,indent=2);stream.write('\n')
print(json.dumps({'summary':str(proof/'DiagnosticSummary.json'),'archives':len(files),'originalHashesMatched':len(rows)},indent=2))
