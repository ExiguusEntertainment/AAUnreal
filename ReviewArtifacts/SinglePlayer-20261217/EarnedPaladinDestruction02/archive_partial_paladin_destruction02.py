#!/usr/bin/env python3
"""Verify earned funding and preserve the timed-out Q6 continuation; never claim Q6 success."""
import collections,datetime as dt,gzip,hashlib,importlib.util,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPaladinDestruction02'
CODEC=ROOT/'Saved/AgentWork/verify_earned_paladin_destruction02.py'
spec=importlib.util.spec_from_file_location('partial02_codec',CODEC);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
need,sha,read=m.need,m.sha,m.read
proof=BASE/NAME;output=proof/'PartialContinuation.json';funded_output=proof/'FundedSource.json'
need(not output.exists() and not funded_output.exists() and not(proof/'Acceptance.json').exists(),'Partial/funded/success output already exists')
invpath=proof/'Invocation.json';exitpath=proof/'ProcessExit.json';inv,exit=read(invpath),read(exitpath)
need(exit['timedOut'] is True and exit['forcedStop'] is True and exit['observedExitCode']==-1 and exit['originalSavesPreserved'] is True,'Not an actual explicit timeout stop')
need(exit['processId']==inv['pid'] and inv['wallTimeoutMinutes']==20,'Wrong bounded process identity')
wall=(m.utc(exit['finishedUtc'])-m.utc(inv['startedUtc'])).total_seconds();need(1200<=wall<=1230,'Timeout chronology differs')
profile=Path(inv['profile']);saves=profile/'Saved/SaveGames';originals=inv['originalSaveHashes'];need(originals,'Missing protected originals')
for row in originals:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected original changed '+row['Path'])
source=next(Path(x['Path']) for x in originals if Path(x['Path']).name==m.ALIAS+'.sav')
need(sha(source.read_bytes())==m.PIN==inv['loadedAliasInitialSha256'].lower(),'Actual source/prelaunch differs')
clone=saves/(m.ALIAS+'.sav');need(sha(clone.read_bytes())==m.PIN,'Cloned original Town5 changed')
snapshot_path=proof/'Editor81-SourceInputs.json';snapshot=read(snapshot_path)
need(inv['moduleSha256'].lower()==snapshot['modules']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'].lower(),'Recorded module differs from Editor81 snapshot')
need(inv['sourceSnapshotSha256'].lower()==sha(snapshot_path.read_bytes()) and inv['snapshotHead']==snapshot['head'],'Consumed snapshot differs')
for file,rel in [('NativeWadGameplayReview.cpp',m.SOURCE),('NativeWadLogicalCampaignViewport.cpp',m.LOGICAL_SOURCE)]:
 need(sha((proof/'LoadedSource'/file).read_bytes())==snapshot['files'][rel],'Consumed source differs '+file)
lineage=proof/'SourceTransit01-Acceptance.json';need(sha(lineage.read_bytes())==m.LINEAGE_PIN==inv['sourceLineageAcceptanceSha256'],'Source acceptance lineage differs')
need(read(lineage)['passed'] is True,'Source lineage not accepted')
initial=m.TaggedSave(source.read_bytes()).state();funded_path=saves/'NativeWadCampaignTown1Review.sav';funded_raw=funded_path.read_bytes();funded=m.TaggedSave(funded_raw).state();funded_pin=sha(funded_raw)
need(funded_pin=='c9875637e73daa6c7c77565ad0a682df1a2e1a4dcf35dcd00dc1b47dced3a37a','Actual funded alias changed')
for state in [initial,funded]:need(state['class']==8 and state['slot']==0 and state['name']=='Campaign Paladin' and state['health']>0 and state['bank']==0,'Wrong earned owner/bank')
need(initial['wallet']==8546 and funded['wallet']==14546 and funded['wallet']==initial['wallet']+3*2000,'Actual funding wallet arithmetic differs')
need(funded['map']=='/Game/Maps/WadTown' and funded['active_quest']==-1 and funded['result_quest']==1 and funded['succeeded'] is True and 958 not in funded['object_types'],'Actual normal funded Q1 result differs')
log=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log';text=log.read_text(encoding='utf-8-sig')
need(text.count('Verified campaign quest 1 turn-in: 20 gold, 0 experience.')==3 and text.count('Collected WAD item type 958. Count 1.')==3,'Normal funding objective/return census differs')
need('Verified campaign quest 6 turn-in:' not in text and 'Prepared Destruction journey completed' not in text,'Unexpected Q6 completion')
errors=re.findall(r'Native WAD walk review failed[^\r\n]*|Fatal error[^\r\n]*|Unhandled Exception[^\r\n]*|Assertion failed[^\r\n]*|Campaign defeat at[^\r\n]*|Defeat recorded[^\r\n]*',text,re.I)
need(not errors,'Native gameplay failure appears; timeout-only classification would be wrong')
maps=[int(x) for x in re.findall(r'LogLoad: LoadMap: /Game/Maps/L(\d+)(?:\?|\s|$)',text)]
need(maps==[25,20,60]*3+[32,71,70,61,40],'Actual funding/Q6 map chronology differs')
prep_path=proof/'Campaign-preparation.json';decisions=read(prep_path)['decisions'];outer=[x for x in decisions if x['target_quest']==6];inner=[x for x in decisions if x['target_quest']==1]
need([x['completed_replays'] for x in outer]==[0,1,2,3] and [x['state'] for x in outer]==[2,2,2,1],'Actual bounded funding/Ready states differ')
need([x['wallet'] for x in outer]==[8546,10546,12546,296] and [x['preparation']['deficit_copper'] for x in outer]==[5704,3704,1704,0],'Actual budget progression differs')
need(len(inner)==3 and all(x['state']==1 and x['preparation']['paid_copper']==0 and x['preparation']['withdrawn_copper']==0 for x in inner),'Funding topups unexpectedly changed money')
need(sum(x['preparation']['paid_copper'] for x in decisions)==14250 and sum(x['preparation']['items_bought'] for x in decisions)==21 and all(x['preparation']['withdrawn_copper']==0 for x in decisions),'Aggregate payment/item-count/withdrawal differs')
expected={361:(14,800),370:(5,450),813:(2,400)}
need({x['type']:(x['missing'],x['unit_price']) for x in outer[0]['preparation']['missing_items']}==expected,'Projected source-priced basket differs')
need(sum(c*p for c,p in expected.values())==14250,'Basket arithmetic differs')
entry_path=saves/'NativeWadCampaignL32Review.sav';entry=m.TaggedSave(entry_path.read_bytes()).state()
need(entry['class']==8 and entry['slot']==0 and entry['name']==initial['name'] and entry['map']=='/Game/Maps/L32' and entry['active_quest']==6 and entry['wallet']==296 and entry['bank']==0,'Actual prepared Q6 entry differs')
need(collections.Counter(entry['object_types'])==collections.Counter(funded['object_types'])+collections.Counter({t:c for t,(c,p) in expected.items()}),'Actual owned basket additions differ')
need(entry['wallet']==funded['wallet']-14250 and all(entry['object_types'].count(t)>=n for t,n in {801:1,361:14,370:6,813:2}.items()),'Prepared wallet/minimum ownership differs')
progress_path=proof/'ReviewProgress.json';progress=read(progress_path)
need(progress['map']=='L40' and progress['health']>0 and progress.get('defeated') is False,'Last actual live L40 state differs')
l40_path=saves/'NativeWadCampaignL40Review.sav';l40=m.TaggedSave(l40_path.read_bytes()).state()
need(l40['map']=='/Game/Maps/L40' and l40['class']==8 and l40['slot']==0 and l40['health']>0 and l40['active_quest']==6 and l40['wallet']==296,'Actual final map arrival snapshot differs')
need('Verified campaign arrival at L40.' in text,'Native actual L40 arrival missing')
need(not (saves/'NativeWadCampaignTown6Review.sav').exists(),'Unexpected final Town6 alias')
funded_record={'schema':1,'recordType':'EarnedFundedSource','scope':'Completed normal funding and aggregate paid-preparation evidence only; originating earned continuation timed out alive before Q6 completion.',
 'fundingVerified':True,'paidPreparationAggregateVerified':True,'individualTradeLedgerValidated':False,'complete':False,'q6Accepted':False,'freshCampaignClaimed':False,
 'sourceAlias':'NativeWadCampaignTown1Review','sourcePath':str(funded_path),'sourceAliasSha256':funded_pin,'sourceState':funded,
 'originalLoadedTown5Sha256':m.PIN,'sourceLineageAcceptanceSha256':m.LINEAGE_PIN,'originalSavesPreserved':True,
 'recordedLoadedModuleSha256':inv['moduleSha256'].lower(),'sourceSnapshotSha256':sha(snapshot_path.read_bytes()),
 'initialWalletCopper':8546,'completedFundingReplays':3,'normalRewardPerReplayCopper':2000,'walletAfterFundingCopper':14546,
 'normalObjectivePickupCount':3,'normalQuest1TurnInCount':3,'withdrawnCopper':0,
 'paidPreparation':{'paidCopper':14250,'itemsBought':21,'purchases':{str(t):{'count':c,'unitPrice':p} for t,(c,p) in expected.items()},'walletAfterPaymentCopper':296,
  'actualL32AliasSha256':sha(entry_path.read_bytes()),'actualL32State':entry},
 'nativeLogSha256':sha(log.read_bytes()),'preparationTraceSha256':sha(prep_path.read_bytes()),'processExitSha256':sha(exitpath.read_bytes()),
 'qualification':'Aggregate native preparation reports, exact before/after saved purse and exact owned-object additions agree. Timeout prevented final journey/transaction-ledger emission, so individual trade-row validation and final Q6 success are not claimed.'}
with funded_output.open('x',encoding='utf-8') as f:json.dump(funded_record,f,indent=2);f.write('\n')
# Flat curated archives deliberately avoid nested Saved directories ignored by git.
inputs=[(invpath,'Partial-Invocation.json.gz'),(exitpath,'Partial-ProcessExit.json.gz'),(log,'Partial-NativeLog.log.gz'),(prep_path,'Partial-Campaign-preparation.json.gz'),(progress_path,'Partial-ReviewProgress.json.gz'),(proof/'Progress.jsonl','Partial-Progress.jsonl.gz'),(snapshot_path,'Partial-Editor81-SourceInputs.json.gz'),(lineage,'Partial-SourceTransit01-Acceptance.json.gz'),(funded_output,'Partial-FundedSource.json.gz'),(Path(__file__),'Partial-ArchiveProducer.py.gz'),(CODEC,'Partial-UnexecutedSuccessVerifierAndCodec.py.gz')]
for f in sorted((proof/'LoadedSource').glob('*')):
 if f.is_file():inputs.append((f,'Partial-LoadedSource-'+f.name+'.gz'))
# Preserve every persisted SaveGames alias, explicitly describing copied vs newly written states.
save_manifest=[];original_by_name={Path(x['Path']).name:x['Hash'].lower() for x in originals}
for f in sorted(saves.glob('*.sav')):
 b=f.read_bytes();h=sha(b);save_manifest.append({'path':str(f),'bytes':len(b),'sha256':h,'copiedProtectedOriginalUnchanged':original_by_name.get(f.name)==h})
 inputs.append((f,'Partial-ProfileSave-'+f.name+'.gz'))
need(all(not(proof/name).exists() for _,name in inputs),'Partial archive output already exists')
files=[]
for f,name in inputs:
 raw=f.read_bytes();h=sha(raw);packed=gzip.compress(raw,mtime=0)
 with(proof/name).open('xb') as o:o.write(packed)
 need(sha(f.read_bytes())==h,'Input changed while archiving '+str(f))
 files.append({'source':str(f),'archive':name,'bytes':len(raw),'sha256':h,'archiveSha256':sha(packed)})
for row in save_manifest:need(sha(Path(row['path']).read_bytes())==row['sha256'],'Persisted profile save changed during archiving')
result={'schema':1,'passed':False,'complete':False,'finalAdventureAccepted':False,'nativeGameplayFailure':False,'classification':'Explicit fixed-wall-timeout partial continuation, alive at L40; not a gameplay failure or Q6 completion.',
 'recordedUtc':dt.datetime.now(dt.timezone.utc).isoformat(),'nativeExit':exit,'wallElapsedSeconds':wall,'originalSavesPreserved':True,
 'sourceAliasSha256':m.PIN,'recordedLoadedModuleSha256':inv['moduleSha256'].lower(),'sourceSnapshotSha256':sha(snapshot_path.read_bytes()),
 'sourceInitial':initial,'fundedSourceRecord':'FundedSource.json','fundedSourceRecordSha256':sha(funded_output.read_bytes()),'fundedSourceAliasSha256':funded_pin,
 'completedFundingReplaysObserved':3,'actualMapLoads':maps,'paidPreparationAggregateVerified':True,'individualTradeLedgerValidated':False,
 'actualPreparedL32Entry':entry,'actualL40Arrival':l40,'lastRecordedTelemetry':progress,
 'nativeSuccessfulExitClaimed':False,'logicalLifecycleCompletionClaimed':False,'freshCampaignClaimed':False,'all30WorldAcceptanceClaimed':False,
 'qualification':'Forced timeout exit -1 is not native success, defeat or gameplay failure. Actual last telemetry is alive. No final adventure reward, viewport cleanup, later L40 outcome or continuous sampled coverage is inferred. Persisted aliases are not automatically treated as live stopped-world captures.',
 'persistedProfileSaveManifest':save_manifest,'files':files}
with output.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2);f.write('\n')
print(json.dumps({'partial':str(output),'fundedRecord':str(funded_output),'fundedRecordSha256':sha(funded_output.read_bytes()),'fundedAliasSha256':funded_pin,'completedFundingReturns':3,'paidCopper':14250,'preparedWallet':296,'profileSaves':len(save_manifest),'archives':len(files),'finalAdventureAccepted':False}))
