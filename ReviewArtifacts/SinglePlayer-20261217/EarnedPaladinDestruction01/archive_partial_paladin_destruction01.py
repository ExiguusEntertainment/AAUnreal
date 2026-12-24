#!/usr/bin/env python3
"""Preserve deliberately stopped earned preparation, never certify Q6 success."""
import datetime as dt
import gzip
import hashlib
import importlib.util
import json
import re
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPaladinDestruction01'
CODEC=ROOT/'Saved/AgentWork/verify_earned_paladin_destruction01.py'
spec=importlib.util.spec_from_file_location('destruction_partial_codec',CODEC)
codec=importlib.util.module_from_spec(spec);spec.loader.exec_module(codec)
need,sha,read=codec.need,codec.sha,codec.read

def main():
    proof=BASE/NAME;output=proof/'PartialContinuation.json'
    need(not output.exists() and not (proof/'Acceptance.json').exists(),'Existing partial/success output')
    invpath=proof/'Invocation.json';stop_path=proof/'ExternalStop.json'
    inv,stop=read(invpath),read(stop_path)
    need(stop.get('intentionalStop') is True and stop.get('complete') is False
         and stop.get('finalAdventureAccepted') is False,'Missing explicit intentional partial stop')
    need(not (proof/'ProcessExit.json').exists(),'A native exit record exists; review it before partial archiving')
    originals=inv['originalSaveHashes'];need(originals,'Missing protected originals')
    for row in originals:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected original changed: '+row['Path'])
    source=next(Path(x['Path']) for x in originals if Path(x['Path']).name==codec.ALIAS+'.sav')
    need(sha(source.read_bytes())==codec.PIN==inv['loadedAliasInitialSha256'].lower(),'Actual source/prelaunch pin differs')
    profile=Path(inv['profile']);clone=profile/'Saved/SaveGames'/(codec.ALIAS+'.sav')
    need(sha(clone.read_bytes())==codec.PIN,'Copied original Town5 changed')
    initial=codec.TaggedSave(source.read_bytes()).state()
    town1=profile/'Saved/SaveGames/NativeWadCampaignTown1Review.sav';first=codec.TaggedSave(town1.read_bytes()).state()
    need(initial['class']==8 and initial['slot']==0 and initial['name']=='Campaign Paladin' and initial['wallet']==8546,'Wrong source owner/purse')
    need(first['map']=='/Game/Maps/WadTown' and first['class']==8 and first['slot']==0 and first['name']==initial['name']
         and first['health']>0 and first['active_quest']==-1 and first['result_quest']==1 and first['succeeded'] is True,'Actual first Q1 return not valid')
    need(first['wallet']==initial['wallet']+2000 and first['bank']==initial['bank']==0 and 958 not in first['object_types'],'Actual source reward/consumption differs')
    need(initial['object_types'].count(801)==0 and first['object_types'].count(801)>=1,'Authored Greater coverage not present in actual return')
    prep_path=proof/'Campaign-preparation.json';prep=read(prep_path);outer=[x for x in prep['decisions'] if x['target_quest']==6]
    need(len(outer)==2 and [x['completed_replays'] for x in outer]==[0,1] and all(x['state']==2 for x in outer),'Partial target/replay scope differs')
    a,b=[x['preparation'] for x in outer]
    need((a['wallet_copper'],a['missing_cost_copper'],a['deficit_copper'])==(8546,14550,6004),'Actual initial deficit differs')
    need((b['wallet_copper'],b['missing_cost_copper'],b['deficit_copper'])==(10546,14250,3704),'Actual first-return deficit/coverage differs')
    need(all(x['preparation']['paid_copper']==0 and x['preparation']['withdrawn_copper']==0 for x in prep['decisions']),'Partial run spent/withdrew money unexpectedly')
    log=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log';raw=log.read_bytes();text=raw.decode('utf-8-sig')
    need(text.count('Verified campaign quest 1 turn-in: 20 gold, 0 experience.')==1,'Does not contain exactly one actual Q1 return')
    need(text.count('Collected WAD item type 958. Count 1.')==1,'First return lacks actual Q1 objective acquisition')
    need('Verified campaign quest 6 turn-in:' not in text and 'Prepared Destruction journey completed' not in text,'Native final adventure completion exists; partial classification needs review')
    maps=[int(x) for x in re.findall(r'LogLoad: LoadMap: /Game/Maps/L(\d+)(?:\?|\s|$)',text)]
    need(maps[:3]==[25,20,60] and maps[3:] and maps[3:]==[25,20,60][:len(maps[3:])] and len(maps[3:])<3,'Not an incomplete second original Q1 funding run')
    progress_path=proof/'ReviewProgress.json';progress=read(progress_path)
    snapshot_path=BASE/'Editor79-SourceInputs.json';snapshot=read(snapshot_path)
    need(inv['moduleSha256'].lower()==snapshot['modules']['AAOriginal'].lower(),'Recorded loaded module/snapshot differs')
    source_code=ROOT/codec.SOURCE;logical_source=ROOT/codec.LOGICAL_SOURCE
    need(sha(source_code.read_bytes())==snapshot['files'][codec.SOURCE] and sha(logical_source.read_bytes())==snapshot['files'][codec.LOGICAL_SOURCE],'Consumed source files differ from captured snapshot')
    lineage=BASE/'EarnedPaladinL73Expiry03/Acceptance.json';lineage_data=read(lineage)
    need(lineage_data.get('passed') is True and lineage_data.get('freshCampaignClaimed') is False,'Earned source lineage missing')
    inputs=[(invpath,'Partial-Invocation.json.gz'),(stop_path,'Partial-ExternalStop.json.gz'),
            (log,'Partial-NativeLog.log.gz'),(prep_path,'Partial-Campaign-preparation.json.gz'),
            (progress_path,'Partial-ReviewProgress.json.gz'),(source,'Partial-OriginalTown5.sav.gz'),
            (clone,'Partial-ClonedTown5.sav.gz'),(town1,'Partial-FirstNormalQ1Town1.sav.gz'),
            (snapshot_path,'Partial-Editor79-SourceInputs.json.gz'),(source_code,'Partial-LoadedGameplayReview.cpp.gz'),
            (logical_source,'Partial-LoadedLogicalCampaignViewport.cpp.gz'),(lineage,'Partial-SourceExpiry03Acceptance.json.gz'),
            (Path(__file__),'Partial-ArchiveProducer.py.gz'),(CODEC,'Partial-SaveCodecAndUnexecutedSuccessVerifier.py.gz')]
    need(all(not (proof/name).exists() for _,name in inputs),'Partial archive output exists')
    manifest=[]
    for path,name in inputs:
        data=path.read_bytes();packed=gzip.compress(data,mtime=0)
        with (proof/name).open('xb') as stream:stream.write(packed)
        manifest.append({'source':str(path),'archive':name,'bytes':len(data),'sha256':sha(data),'archiveSha256':sha(packed)})
    profile_manifest=[{'path':str(p),'bytes':p.stat().st_size,'sha256':sha(p.read_bytes())}
                      for p in sorted((profile/'Saved/SaveGames').glob('*.sav'))]
    result={'schema':1,'passed':False,'complete':False,'finalAdventureAccepted':False,
            'recordedUtc':dt.datetime.now(dt.timezone.utc).isoformat(),
            'scope':'Deliberately stopped earned Town5 preparation after one normal Q1 funding return. Second Q1 funding run incomplete; Q6 was not launched or completed. Not fresh campaign or final-release acceptance.',
            'intentionalStop':stop,'originalSavesPreserved':True,'sourceAliasSha256':codec.PIN,
            'prelaunchLoadedAliasSha256':inv['loadedAliasInitialSha256'].lower(),'recordedLoadedModuleSha256':inv['moduleSha256'].lower(),
            'sourceLineageAcceptanceSha256':sha(lineage.read_bytes()),'sourceInitial':initial,'firstNormalFundingReturn':first,
            'completedFundingReplaysObserved':1,'actualMapLoads':maps,
            'budgetEvidence':{'walletBefore':8546,'walletAfterFirstReturn':10546,'normalRewardCopper':2000,
                'missingBasketBefore':14550,'missingBasketAfterFirstReturn':14250,
                'ownedGreaterCountBefore':initial['object_types'].count(801),'ownedGreaterCountAfter':first['object_types'].count(801),
                'coverageReductionCopper':300,'deficitBefore':6004,'deficitAfterFirstReturn':3704,'paidCopper':0,'withdrawnCopper':0},
            'lastRecordedTelemetry':{'utc':progress['utc'],'map':progress['map'],'point':progress['next_point'],
                'health':progress['health'],'mana':progress['mana'],'position':progress['position']},
            'observedNativeExitCode':None,'nativeExitRecordPresent':False,'nativeSuccessfulExitClaimed':False,
            'logicalLifecycleCompletionClaimed':False,'freshCampaignClaimed':False,'all30WorldAcceptanceClaimed':False,
            'nativeFailureMarkerPresent':bool(re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|Campaign defeat at|Defeat recorded',text,re.I)),
            'qualification':'External interruption is not native success/failure proof. No native exit code, viewport cleanup, second funding completion or final-adventure outcome is inferred. SaveGames manifest lists persisted snapshots, not a live stopped-world capture; only critical inputs above are archived.',
            'persistedProfileSaveManifest':profile_manifest,'files':manifest}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'output':str(output),'completedFundingReturns':1,'deficitBefore':6004,'deficitAfter':3704,'archives':len(manifest),'finalAdventureAccepted':False}))

if __name__=='__main__':main()
