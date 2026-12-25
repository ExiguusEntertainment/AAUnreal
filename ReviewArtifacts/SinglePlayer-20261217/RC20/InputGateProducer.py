#!/usr/bin/env python3
"""Read-only final RC20 source/regression/earned gates; optional exclusive input ledger. No build/native launch."""
import argparse,datetime,hashlib,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def read(path):return json.loads(path.read_text(encoding='utf-8-sig'))
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--editor-label',required=True);parser.add_argument('--earned-q5-name',required=True)
    parser.add_argument('--regression-verification',required=True,type=Path);parser.add_argument('--expected-tests',required=True,type=int)
    parser.add_argument('--earned-l44-verification',required=True,type=Path)
    parser.add_argument('--output',type=Path);a=parser.parse_args()
    need(re.fullmatch(r'Editor[1-9][0-9]*',a.editor_label) and re.fullmatch(r'EarnedPaladinL73[A-Za-z0-9]+',a.earned_q5_name),'Invalid actual snapshot/earned name')
    need(a.expected_tests>=433,'Expected regression count must cover at least all existing 433 tests')
    snapshot_path=BASE/(a.editor_label+'-SourceInputs.json');snapshot=read(snapshot_path)
    for rel,pin in snapshot['files'].items():need(sha(ROOT/rel)==pin.lower(),'Actual final source differs from snapshot: '+rel)
    for rel,pin in snapshot['modules'].items():need(sha(ROOT/rel)==pin.lower(),'Actual final module differs from snapshot: '+rel)
    need(snapshot['modules'] and any(x.endswith('UnrealEditor-AAOriginal.dll') for x in snapshot['modules']) and any(x.endswith('UnrealEditor-AAOriginalTests.dll') for x in snapshot['modules']),'Missing final production/tests module binding')
    regression=read(a.regression_verification)
    need(regression.get('passed') is True and regression.get('complete') is True and regression.get('native_exit_code')==0
         and regression.get('tests_passed')==a.expected_tests and regression.get('native_crash') is False,'Actual final full regression result/count failed')
    need(regression.get('source_snapshot_sha256')==sha(snapshot_path),'Full regression is not from the actual final source snapshot; no earlier logging-only waiver')
    need({k:v.lower() for k,v in regression['module_hashes'].items()}=={k:v.lower() for k,v in snapshot['modules'].items()},'Full regression final module hashes differ')
    q5_path=BASE/a.earned_q5_name/'Acceptance.json';q5=read(q5_path)
    need(q5.get('passed') is True and q5.get('complete') is True and q5.get('freshCampaignClaimed') is False
         and q5.get('sourceFailedPaladin09RemainsFailed') is True and q5.get('sourceAlias')=='NativeWadCampaignL73Review'
         and q5.get('sourceAliasSha256')=='3871b8bb6a2a23f6695187bac5282b70eb173f77c9630840bc64bdddc732b256',
         'Required actual earned Paladin09 L73 arrival acceptance is missing/overclaimed')
    need(q5.get('sourceSnapshotSha256')==sha(snapshot_path) and q5.get('recordedLoadedModuleSha256')==snapshot['modules']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'].lower(),
         'Required earned Q5 trace does not bind the actual final snapshot/module')
    need(q5.get('objectiveType')==918 and q5.get('objectiveConsumed') is True and q5.get('rewardCopper')==7500
         and q5.get('sourceRewardXP')==0 and q5.get('originalSavesPreserved') is True,'Required normal earned Q5 objective/reward/protection failed')
    l44_path=a.earned_l44_verification;l44=read(l44_path)
    need(l44.get('passed') is True and l44.get('complete') is True and l44.get('freshCampaignClaimed') is False
         and l44.get('originalSavesPreserved') is True,'New earned L44 proof must pass completely with preserved originals and earned-only scope')
    need(l44.get('sourceSnapshotSha256')==sha(snapshot_path)
         and l44.get('recordedLoadedModuleSha256')==snapshot['modules']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'].lower(),
         'New earned L44 proof does not bind actual final snapshot/module')
    need(l44.get('sourceAlias')=='NativeWadCampaignL44Review'
         and re.fullmatch(r'[0-9a-f]{64}',l44.get('sourceAliasSha256','')) is not None,
         'New earned L44 proof is not bound to an actual L44 arrival alias')
    l44_final=l44.get('final',{})
    need(l44_final.get('map')=='/Game/Maps/WadTown' and l44_final.get('class')==8 and l44_final.get('health',0)>0
         and l44_final.get('active_quest')==-1 and l44_final.get('result_quest')==4 and l44_final.get('succeeded') is True,
         'New earned L44 proof lacks actual successful live Paladin Town4 return')
    destruction_path=BASE/'EarnedPaladinDestruction03/Acceptance.json';destruction=read(destruction_path)
    need(destruction.get('passed') is True and destruction.get('complete') is True and destruction.get('freshCampaignClaimed') is False
         and destruction.get('objectiveType')==956 and destruction.get('objectiveConsumed') is True and destruction.get('rewardGold')==100
         and destruction.get('rewardXP')==350000 and destruction.get('actualQuest6Sequence')==[32,71,70,61,40],
         'Required earned paid final adventure Destruction03 did not pass')
    builder=ROOT/'tools/release/BuildWindowsRelease.ps1';text=builder.read_text(encoding='utf-8-sig')
    need("'-UbtArgs=-NoUBA -MaxParallelActions=4'" in text and "'-NoUBA'" in text,'Release builder no longer has reviewed NoUBA/concurrency flags')
    records=[(l44_path,'RequiredEarnedL44-Acceptance.json'),(snapshot_path,'ChosenEditorSnapshot.json'),(q5_path,'RequiredEarnedQ5-Acceptance.json'),(a.regression_verification,'RequiredRegression-Verification.json'),(destruction_path,'RequiredDestruction03-Acceptance.json')]
    result={'schema':1,'passed':True,'preparedUtc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'editorLabel':a.editor_label,'earnedQ5Name':a.earned_q5_name,'earnedL44Verification':str(l44_path.resolve()),'earnedL44AcceptanceSha256':sha(l44_path),'earnedQ5AcceptanceSha256':sha(q5_path),'earnedProofsLinkedByExactFinalSnapshotAndModule':True,'fullRegressionTests':a.expected_tests,'finalFullRegressionRequired':True,'earlierRegressionWaiverUsed':False,'sourceSnapshotSha256':sha(snapshot_path),'moduleHashes':snapshot['modules'],'sourceFilesVerified':len(snapshot['files']),'builderSha256':sha(builder),'NoUBAAndMaxParallelActions4Verified':True,'inputs':[{'path':str(path.resolve()),'archive':name,'sha256':sha(path)} for path,name in records],'freshCandidateCampaignsStillRequired':True,'installed':False,'published':False}
    if a.output:
        need(a.output.parent.is_dir() and not a.output.exists() and all(not(a.output.parent/name).exists() for _,name in records),'Exclusive final input ledger outputs already exist/missing parent')
        for path,name in records:
            with (a.output.parent/name).open('xb') as stream:stream.write(path.read_bytes())
        with a.output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps(result))
if __name__=='__main__':main()
