#!/usr/bin/env python3
"""Preserve the actual failed RC18 Paladin09 run and sampled/aura evidence; no native launch or save edit."""
import gzip,hashlib,importlib.util,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
NAME='Loop13-Shipping-Paladin-20261217-09'
PROOF=ROOT/'ReviewArtifacts'/NAME
PROFILE=ROOT/'Saved'/(NAME+'ShippingRehearsalProfile')
def need(ok,msg):
 if not ok:raise ValueError(msg)
def sha(b):return hashlib.sha256(b).hexdigest()
def digest(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
 return h.hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
output=PROOF/'FailureSummary.json';need(not output.exists(),'Failure output already exists')
inv=read(PROOF/'Invocation.json');process=read(PROOF/'Campaign-process.json');exit=read(PROOF/'Campaign-exit.json');launch=read(Path(process['launchRecord']))
report_path=PROFILE/'Saved/ShippingRehearsal.json';report=read(report_path);observer=read(PROFILE/'Saved/ShippingRehearsal/Loop13-campaign-state.json')
need(report['passed'] is False and observer['complete'] is False and observer['passed'] is False,'Not an actual incomplete failure')
need(report['map']=='L73' and report['driver_point']==79 and report['class']==8,'Wrong failure owner/location')
need(exit['observedExitCode']==0 and exit['timedOut'] is False and exit['forcedStop'] is False and exit['processId']==process['processId'],'Actual native exit differs')
need(inv['initiallyEmpty'] is True and inv['configuration']=='Shipping' and inv['characterClass']=='Paladin','Not a fresh Shipping Paladin')
need(inv['packageSourceCommit'].startswith('13eaef4c'),'Wrong frozen RC18 source')
need(process['launchExecutableSha256'].lower()==inv['executableSha256'].lower()==launch['executableSha256'].lower(),'Actual launch hash differs')
need(digest(Path(inv['executable']))==inv['executableSha256'].lower(),'Original packaged executable changed')
for row in inv['archiveFiles']:need(digest(Path(row['Path']))==row['Hash'].lower(),'Original content archive changed '+row['Path'])
package=Path(inv['executable']).parents[3];release=package/'ReleaseBuild.json';need(digest(release)==inv['packageManifestSha256'].lower(),'Original release manifest changed')
need(len(observer['observed_defeats'])==1 and observer['observed_defeats'][0]['revived'] is False,'Wrong native defeat census/revival')
need(observer['observed_defeats'][0]['quest']==5 and observer['observed_defeats'][0]['map']==73,'Wrong observed defeat')
need([*dict.fromkeys(x['quest'] for x in observer['returns'] if x['succeeded'])]==[0,1,2,3,4],'Actual successful distinct quests differ')
collector=exit['progressCollection'];need(collector['complete'] is True and collector['partialReads']==0 and not collector['errors'],'Actual complete progress collection differs')
history_path=PROOF/'Campaign-progress.jsonl';history=[json.loads(x) for x in history_path.read_text(encoding='utf-8-sig').splitlines() if x]
need(len(history)==collector['snapshots']==1222,'Actual history snapshot census differs')
l73=[x for x in history if x.get('map')=='L73'];need(l73 and l73[-1]['next_point']==76,'Last actual L73 sample differs')
keys=['utc','world_seconds','next_point','health','mana','food','water','poison','movement_mode','position','entered_runes','ready_item','ready_slot','inventory_open','owned_rune_indices']
def sample(x):
 r={k:x.get(k) for k in keys};r['counts']={str(t):x['inventory_types'].count(t) for t in [800,801,805,362,370]};return r
last=sample(l73[-1]);need(last['health']==3841 and last['mana']==3646 and last['movement_mode']==5,'Wrong last pre-defeat vitals/mode')
spec=importlib.util.spec_from_file_location('save_codec',ROOT/'Saved/AgentWork/verify_earned_paladin_l73_expiry03.py');codec=importlib.util.module_from_spec(spec);spec.loader.exec_module(codec)
auras=[]
for alias in ['NativeWadCampaignL73Review','NativeWadL73PotionsReview','NativeWadL73AllPotionsReview']:
 p=PROFILE/'Saved/SaveGames'/(alias+'.sav');raw=p.read_bytes();reader=codec.TaggedSave(raw);state=reader.state();opt=dict(x.split('=',1) for x in reader.string('PlayerOptions').split('?') if '=' in x)
 auras.append({'alias':alias,'sha256':sha(raw),'map':state['map'],'class':state['class'],'level':state['level'],'health':state['health'],'mana':state['mana'],'xp':state['xp'],'successfulCasts':int(opt['WadCasts']),'ownedEffects':opt['WadOwnedEffects'],'attributes':opt['WadAttributes'],'counts':{str(t):state['object_types'].count(t) for t in [800,801,805,362,370]}})
old=ROOT/'ReviewArtifacts/SinglePlayer-20261217/EarnedPaladinL73Expiry03/NativeWadL73AllPotionsReview.sav.gz';oldraw=gzip.decompress(old.read_bytes());current=(PROFILE/'Saved/SaveGames/NativeWadL73AllPotionsReview.sav').read_bytes()
identical=current==oldraw
old08=read(ROOT/'ReviewArtifacts/Loop13-Shipping-Paladin-20261217-08/ResourceAuraAudit.json')
old03log=ROOT/'Saved/Logs/SinglePlayer-20261217-EarnedPaladinL73Expiry03.log';old03=old03log.read_text(encoding='utf-8-sig').splitlines()
expiry=next(x for x in old03 if 'Verified L73 flight expires before the rolling boulder lane.' in x);shield=next(x for x in old03 if 'Cast Spirit Shield for 1000 mana.' in x)
need(old03.index(expiry)<old03.index(shield),'Earlier earned chronology changed')
audit={'schema':1,'scope':'Actual RC18 Paladin09 failure resource/aura/sampling audit only. Earlier cold-checkpoint success does not reverse this fresh failure.',
 'savedAliases':auras,'lastActualL73Samples':[sample(x) for x in l73[-10:]],'collector':collector,'historySha256':digest(history_path),
 'oldExpiry03Comparison':{'archivedSource':str(old.relative_to(ROOT)),'archiveSha256':digest(old),'rawBytesIdenticalToCurrentAllPotions':identical,'oldRawSha256':sha(oldraw),'currentRawSha256':sha(current),'expiryCompletedLog':expiry,'firstSuccessfulSpiritShieldLog':shield,'firstShieldWasAfterExpiry':True,'qualification':'Cold earned replay has different live controller and attack chronology; the prior success did not prove airborne ward renewal.'},
 'prior08Comparison':{'auditSha256':digest(ROOT/'ReviewArtifacts/Loop13-Shipping-Paladin-20261217-08/ResourceAuraAudit.json'),'lastActualSample':old08['lastActualL73Samples'][-1]},
 'observedFacts':['Current last sample76 is alive, flying, with runes45, empty ready item and remaining healing/mana/flight stock.','The collector completed all its periodic reads without error, but it does not sample every frame. No point79 pre-defeat sample is present.','Native reported point79 defeat and independent observer records revived=false. Positive report HP/MP after defeat are not used as live survival evidence.'],
 'limitations':['No per-hit damage owner/mask, real-time ward power/duration or per-use healing event ledger was exported by Shipping.','Object-count decreases do not by themselves distinguish consumption/drop or reconstruct the missing frame interval.','No claim of a missing rune, depleted stock, failed cast roll sequence, input timing cause, regeneration failure or exact lethal attacker is made.']}
audit_path=PROOF/'ResourceAuraAudit.json'
if audit_path.exists():need(read(audit_path)==audit,'Existing initial audit differs')
else:
 with audit_path.open('x',encoding='utf-8') as f:json.dump(audit,f,indent=2);f.write('\n')
# Every archived file is flat so nested Saved gitignore patterns cannot hide curated proof.
profile_files=sorted(p for p in PROFILE.rglob('*') if p.is_file());need(all(not p.is_symlink() for p in profile_files),'Unexpected linked profile input')
metadata=sorted(p for p in PROOF.iterdir() if p.is_file() and p.suffix!='.gz')
inputs=[]
for i,p in enumerate(profile_files):inputs.append((p,f'Preserved-Profile-{i:03d}-{p.name}.gz'))
for i,p in enumerate(metadata):inputs.append((p,f'Preserved-Evidence-{i:03d}-{p.name}.gz'))
inputs += [(release,'Preserved-ReleaseBuild.json.gz'),(Path(process['launchRecord']),'Preserved-LaunchRecord.json.gz'),(Path(__file__),'Preserved-ArchiveProducer.py.gz'),(ROOT/'Saved/Logs'/f'{NAME}-Campaign.log.stdout','Preserved-Runtime.stdout.gz'),(ROOT/'Saved/Logs'/f'{NAME}-Campaign.log.stderr','Preserved-Runtime.stderr.gz')]
inputs.append((ROOT/'Saved/AgentWork/archive_rc18_paladin09_failure.py','Preserved-InitialArchiveProducer.py.gz'))
files=[]
for p,n in inputs:
 raw=p.read_bytes();before=sha(raw);packed=gzip.compress(raw,mtime=0)
 if (PROOF/n).exists():need((PROOF/n).read_bytes()==packed,'Existing gzip differs; refusing overwrite '+n)
 else:
  with(PROOF/n).open('xb') as f:f.write(packed)
 need(digest(p)==before,'Input changed during preservation '+str(p))
 files.append({'source':str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p),'archive':n,'bytes':len(raw),'sha256':before,'archiveSha256':sha(packed)})
need(sorted(p for p in PROFILE.rglob('*') if p.is_file())==profile_files,'Profile file set changed')
for p in profile_files:
 row=next(x for x in files if x['source']==(str(p.relative_to(ROOT)) if p.is_relative_to(ROOT) else str(p)));need(digest(p)==row['sha256'],'Profile changed after archive '+str(p))
result={'schema':1,'passed':False,'complete':False,'nativeSemanticFailure':True,'scope':'Incomplete fresh RC18 Paladin09 campaign, not accepted. Earlier earned replays and other class profiles do not replace this failed run.',
 'failure':report['failure'],'map':report['map'],'routePoint':report['driver_point'],'reportedPostDefeatHealth':report['health'],'reportedPostDefeatMana':report['mana'],
 'postDefeatVitalsQualification':'Positive final report vitals do not establish revival; independent observer records actual defeat with revived=false.',
 'successfulQuests':list(dict.fromkeys(x['quest'] for x in observer['returns'] if x['succeeded'])),'uniqueMaps':sorted(set(observer['maps'])),'mapVisits':len(observer['maps']),
 'observedDefeats':observer['observed_defeats'],'nativeExit':exit,'sourceCommit':inv['packageSourceCommit'],'executableSha256':inv['executableSha256'],
 'originalPackageHashesMatch':True,'originalProfileUnchanged':True,'preservedProfileFileCount':len(profile_files),'allProfileFilesBeforeAfterHashMatched':True,
 'lastActualL73Sample':last,'progressCoverageQualification':'1222 periodic snapshots were collected without read errors. Complete collector output is not a per-frame timeline; last retained76 precedes actual reported79 defeat.',
 'resourceAuraAuditSha256':digest(audit_path),'resourceQualification':'Supplies remain in the last sample; individual use/damage events and live ward status remain unlogged. No damage attribution is fabricated.',
 'originalAllPotionsBytesEqualPriorEarnedSource':identical,'archiveRecoveryQualification':'Initial archive producer stopped on formatting the external M-drive release-manifest path after creating some archives. This resumer rechecked every existing gzip against immutable raw bytes, never overwrote it, and created only missing outputs; both producers are retained.','files':files}
with output.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2);f.write('\n')
for row in files:
 packed=(PROOF/row['archive']).read_bytes();need(sha(packed)==row['archiveSha256'] and sha(gzip.decompress(packed))==row['sha256'],'Archive/raw verification failed')
with(PROOF/Path(__file__).name).open('xb') as f:f.write(Path(__file__).read_bytes())
print(json.dumps({'proof':str(PROOF),'profileFiles':len(profile_files),'flatArchives':len(files),'maps':len(result['uniqueMaps']),'quests':result['successfulQuests'],'samePreflightAsEarned03':identical,'lastSample':last},indent=2))
