#!/usr/bin/env python3
"""Read-only earned L73 earlier Potions-to-Q5-Town verifier; never launch UE or edit saves.
Creates Acceptance.json and archives exclusively only after root confirms native success.
This continuation does not reverse or replace the failed RC17 fresh Paladin08 campaign.
"""
import argparse,datetime as dt,gzip,hashlib,json,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPaladinL73Transit01'
ALIAS='NativeWadL73PotionsReview'
PIN='ca4f7699dcabb68076833e46183b3a8da3ba037b587067a962f10dd149fe3bb1'
SOURCE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp'
LOGICAL_SOURCE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadLogicalCampaignViewport.cpp'
QUEST='Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC/QUEST5.INI'
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(raw):return hashlib.sha256(raw).hexdigest()
def read(path):return json.loads(path.read_text(encoding='utf-8-sig'))
def utc(value):
    v=dt.datetime.fromisoformat(value.replace('Z','+00:00'));need(v.tzinfo is not None,'Missing timezone');return v
class TaggedSave:
    def __init__(self,raw):self.raw=raw
    def fs(self,i,end=None):
        b=self.raw;end=len(b) if end is None else end
        need(i+4<=end,'Truncated string length');n=struct.unpack_from('<i',b,i)[0];i+=4
        need(0<n<1000000 and i+n<=end,'Invalid FString')
        return b[i:i+n-1].decode(),i+n
    def tree(self,i,end=None):
        name,i=self.fs(i,end);n=struct.unpack_from('<i',self.raw,i)[0];i+=4
        need(0<=n<16,'Invalid complete type')
        for _ in range(n):_,i=self.tree(i,end)
        return name,i
    def tag(self,i,end):
        typ,i=self.tree(i,end);need(i+5<=end,'Truncated property tag')
        size,flags=struct.unpack_from('<iB',self.raw,i);i+=5
        need((flags&~0x18)==0,'Unsupported property tag flags')
        need(size>=0 and i+size<=end,'Invalid property extent')
        return (typ,size,flags,i),i+size
    def find(self,name):
        key=struct.pack('<i',len(name)+1)+name.encode()+b'\0';at=self.raw.find(key)
        need(at>=0,'Missing tagged property '+name);return self.tag(at+len(key),len(self.raw))[0]
    def fields(self,i,end,exact=False):
        result={}
        while i<end:
            name,i=self.fs(i,end)
            if name=='None':
                need(not exact or i==end,'Trailing struct bytes');return result,i
            need(name not in result,'Duplicate struct field');result[name],i=self.tag(i,end)
        raise ValueError('Missing struct terminator')
    def string(self,name):
        typ,n,f,i=self.find(name);need(typ=='StrProperty','Wrong string type');return self.fs(i,i+n)[0]
    def state(self):
        options=dict(x.split('=',1) for x in self.string('PlayerOptions').split('?') if '=' in x)
        typ,n,f,i=self.find('Quest');need(typ=='StructProperty','Wrong Quest type');q,_=self.fields(i,i+n,True)
        def integer(name,default):
            if name not in q:return default
            t,size,flags,at=q[name];need(t=='IntProperty' and size==4,'Wrong Quest integer');return struct.unpack_from('<i',self.raw,at)[0]
        result={'map':self.string('LevelPackage'),'class':int(options['WadClass']),'slot':int(options['WadCharacterSlot']),
                'name':bytes.fromhex(options['WadNameHex']).decode(),'health':int(options['WadHealth']),'mana':int(options['WadMana']),
                'xp':int(options['WadXP']),'level':int(options['WadLevel']),
                'wallet':100*integer('Gold',0)+integer('CopperRemainder',0),
                'active_quest':integer('Active',-1),'result_quest':integer('ResultQuest',-1),
                'succeeded':bool(q.get('bSucceeded',('BoolProperty',0,0,0))[2]&0x10),
                'object_types':[int(x.split(':')[0]) for x in options['WadObjectData'].split(';')[2].split(',') if x]}
        need(result['wallet']>=0,'Negative saved purse');return result
    def archived_level(self,package):
        typ,n,f,i=self.find('VisitedLevels');need(typ=='MapProperty','Wrong world-state map type');end=i+n
        removed,count=struct.unpack_from('<ii',self.raw,i);i+=8;need(removed==0 and 0<count<300,'Unexpected visited-world map header')
        found=None
        for _ in range(count):
            key,i=self.fs(i,end);fields,i=self.fields(i,end)
            if key==package:need(found is None,'Duplicate archived world');found=fields
        need(i==end and found is not None,'Missing/invalid archived '+package);return found

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--evidence',type=Path,default=BASE/NAME)
    p.add_argument('--snapshot',type=Path,default=BASE/NAME/'Editor81-SourceInputs.json')
    p.add_argument('--log',type=Path,default=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log')
    p.add_argument('--source-code',type=Path,default=BASE/NAME/'LoadedSource/NativeWadGameplayReview.cpp')
    p.add_argument('--logical-source',type=Path,default=BASE/NAME/'LoadedSource/NativeWadLogicalCampaignViewport.cpp')
    p.add_argument('--module',type=Path,help='Optional immutable loaded Editor81 DLL copy.')
    a=p.parse_args();proof=a.evidence;output=proof/'Acceptance.json'
    need(proof.name==NAME and not output.exists(),'Wrong identity or existing acceptance')
    invpath,exitpath=proof/'Invocation.json',proof/'ProcessExit.json'
    inv,process,snapshot=read(invpath),read(exitpath),read(a.snapshot)
    need(type(process.get('observedExitCode')) is int and process['observedExitCode']==0
        and process.get('timedOut') is False and process.get('originalSavesPreserved') is True,'Native exit/protection failed')
    if 'forcedStop' in process:need(process['forcedStop'] is False,'Forced native stop')
    for k in ('pid','processId'):
        if k in process:need(process[k]==inv['pid'],'Exit PID mismatch')
    need(utc(process['finishedUtc'])>=utc(inv['startedUtc']),'Invalid exit chronology')
    module=inv['moduleSha256'].lower();need(module==snapshot['modules']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'].lower(),'Recorded loaded module differs from Editor81 snapshot')
    need(inv.get('snapshotHead','').lower()==snapshot['head'].lower(),'Prelaunch consumed-snapshot HEAD metadata differs')
    need(re.fullmatch(r'[0-9a-fA-F]{40}',inv['sourceCommit']) is not None,'Invalid checkout HEAD metadata')
    need(inv.get('sourceSnapshotSha256','').lower()==sha(a.snapshot.read_bytes()),'Consumed snapshot bytes differ')
    need(inv.get('declaredEditorBuild')=='Editor81' and inv.get('wallTimeoutMinutes')==20,'Wrong build or wall bound')
    if a.module:need(sha(a.module.read_bytes())==module,'Immutable loaded module differs')
    need(sha((proof/'Editor81-SourceInputs.json').read_bytes())==inv['sourceSnapshotSha256'].lower(),'Archived consumed snapshot differs')
    need((utc(process['finishedUtc'])-utc(inv['startedUtc'])).total_seconds()<=20*60+30,'Observed wall duration exceeded the bounded run including cleanup')
    code_bytes=a.source_code.read_bytes();logical_bytes=a.logical_source.read_bytes()
    need(sha(code_bytes)==snapshot['files'][SOURCE].lower(),'Supplied route source differs from actual snapshot')
    need(sha(logical_bytes)==snapshot['files'][LOGICAL_SOURCE].lower(),'Supplied logical source differs from actual snapshot')
    code=code_bytes.decode('utf-8-sig');logical_code=logical_bytes.decode('utf-8-sig')
    need('bool IsL73SurvivalRoute() const' in code,'Missing whole-L73 survival eligibility')
    helper=code.split('bool IsL73SurvivalRoute() const',1)[1].split('bool NeedsL73SpiritShield',1)[0]
    need('return bNamedCampaign && CampaignRoute && CampaignRoute->Map==73;' in helper
        and 'Player.CanFly()' not in helper and 'IsMovingOnGround' not in helper,'Airborne transit is still excluded or map scope changed')
    need(code.count('if (!IsL73SurvivalRoute()')==1 and code.count('if (IsL73SurvivalRoute()')==1,'Ward and owned healing no longer share actual L73 admission')
    for marker in ('L73 airborne transit admits owned Spirit Shield input at point %d',
                   'L73 airborne transit admits owned healing input at point %d'):
        need(marker in code,'Consumed source lacks actual airborne input marker '+marker)
    need(re.search(r'case ECampaignAction::FlightEnded:\s*return !Player.CanFly\(\) && Player.GetCharacterMovement\(\)->IsMovingOnGround\(\);',code),'Original expiry/grounding completion changed')
    need('Mode==TEXT("campaignl73chain")' in logical_code,'Earned logical mode missing')
    cross=code.split('case ECampaignAction::CrossDoor:',1)[1].split('case ECampaignAction::',1)[0]
    need('CampaignRoute->Map==73' in cross and 'Step.Index==18' in cross and 'CloseCampaignMeleePathBlocker(Player,Approach)' in cross
        and 'FightCampaignEncounter(Player,*Blocker,true)' in cross and 'Step.Destination' in cross,'Actual body-blocker normal combat admission/source approach contract differs')

    need('NextPoint = int32(Saved - Actions.GetData()) + 1;' in code
        and 'Slot == TEXT("NativeWadL73PotionsReview") ? 2 : 1' in code,'Actual alias resume/owned-flight guard changed')
    opts=inv['arguments']
    for arg in [f'/Game/Maps/L73?WadLoad={ALIAS}','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewNamedTactics','-WadReviewPaladin']:
        need(arg in opts,'Missing exact earned launch argument '+arg)
    need(any('AA.ExportNativeWadPortReview campaignl73chain ' in x for x in opts),'Wrong earned route')
    need(not any(re.search(r'(?i)Wad(?:Items|XP|Health|Mana|Attributes)=',x) for x in opts),'Injected startup advancement')
    need(inv.get('loadedAlias')==ALIAS and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Prelaunch alias differs')
    rows=inv['originalSaveHashes'];need(rows and len({x['Path'].lower() for x in rows})==len(rows),'Invalid original hash list')
    for row in rows:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected original changed: '+row['Path'])
    source=next(Path(x['Path']) for x in rows if Path(x['Path']).name==ALIAS+'.sav')
    need(sha(source.read_bytes())==PIN,'Pinned actual Paladin08 Potions source differs')
    expected_source=ROOT/'Saved/Loop13-Shipping-Paladin-20261217-08ShippingRehearsalProfile/Saved/SaveGames'
    need(source.parent.resolve()==expected_source.resolve(),'Loaded source is not the actual Paladin08 profile')
    need(inv.get('sourceProfile')=='Loop13-Shipping-Paladin-20261217-08ShippingRehearsalProfile','Wrong source profile identity')
    origin_path=proof/'SourcePaladin08-Invocation.json';origin=read(origin_path)
    origin_actual=ROOT/'ReviewArtifacts/Loop13-Shipping-Paladin-20261217-08/Invocation.json'
    need(sha(origin_path.read_bytes())==sha(origin_actual.read_bytes())==inv.get('sourceOriginInvocationSha256','').lower(),'Actual Paladin08 origin changed')
    need(origin.get('name')=='Loop13-Shipping-Paladin-20261217-08' and origin.get('configuration')=='Shipping'
        and origin.get('characterClass')=='Paladin' and origin.get('packageSourceCommit')=='a8145734846a7fffd3731b64a8c2b8ced421eb87','Wrong original RC17 campaign origin')
    failed_path=proof/'SourcePaladin08-FailedShippingReport.json';failed=read(failed_path)
    failed_actual=expected_source.parent/'ShippingRehearsal.json'
    need(sha(failed_path.read_bytes())==sha(failed_actual.read_bytes())==inv.get('sourceFailedReportSha256','').lower(),'Original failed campaign report changed')
    need(failed.get('passed') is False and failed.get('class')==8,'Original failed campaign must remain failed')
    need(not any(Path(x['Path']).name=='NativeWadCampaignTown5Review.sav' for x in rows),'Source unexpectedly already contains final Town5 alias')
    initial_parser=TaggedSave(source.read_bytes());initial=initial_parser.state();profile=Path(inv['profile'])
    need(profile.name==f'Loop13-{NAME}-ShippingRehearsal','Wrong isolated earned profile')
    clone=profile/'Saved/SaveGames'/(ALIAS+'.sav');need(sha(clone.read_bytes())==PIN,'Loaded alias copy changed')
    need(initial['map']=='/Game/Maps/L73' and initial['class']==8 and initial['slot']==0 and initial['level']==7
        and initial['health']==2964 and initial['mana']==3855 and initial['xp']==597875 and initial['active_quest']==5,'Actual source identity/vitals/quest differs')
    need(initial['object_types'].count(805)>=2 and all(t in initial['object_types'] for t in [315,316,317]),'Actual flight supplies or owned ward runes missing')
    need(918 not in initial['object_types'],'Source already owns quest Wand')
    initial_options=dict(x.split('=',1) for x in initial_parser.string('PlayerOptions').split('?') if '=' in x)
    need(initial_options.get('WadOwnedEffects')=='1~spell:97,0,15,1,32.533331900835037','Actual earlier checkpoint ward state differs')
    actual_all=profile/'Saved/SaveGames/NativeWadL73AllPotionsReview.sav'
    all_state=TaggedSave(actual_all.read_bytes()).state()
    need(all_state['map']=='/Game/Maps/L73' and all_state['class']==8 and all_state['slot']==0
        and all_state['name']==initial['name'] and all_state['active_quest']==5 and all_state['health']>0
        and all_state['object_types'].count(805)==initial['object_types'].count(805)+1,
        'Earlier transit did not normally collect the third authored flight potion and save its actual checkpoint')
    final_path=profile/'Saved/SaveGames/NativeWadCampaignTown5Review.sav';final=TaggedSave(final_path.read_bytes()).state()
    need(final['map']=='/Game/Maps/WadTown' and final['class']==8 and final['slot']==0 and final['name']==initial['name']
        and final['health']>0 and final['result_quest']==5 and final['succeeded'] is True,'Actual final named Town5 result differs')
    need(final['wallet']==initial['wallet']+7500,'Actual saved 75-gold reward arithmetic differs; investigate any earned currency before accepting')
    need(918 not in final['object_types'],'Source-required Wand consumption did not occur')
    quest_bytes=(ROOT/QUEST).read_bytes();q=quest_bytes.decode('latin1')
    need(re.search(r'^gold\s*=\s*75\s*$',q,re.M) and re.search(r'^experience\s*=\s*0\s*$',q,re.M)
        and re.search(r'^questobj\s*=\s*918\s*$',q,re.M) and re.search(r'^keepobj\s*=\s*FALSE\s*$',q,re.M),'Original Q5 reward/objective rules differ')
    recovery=profile/'Saved/SaveGames/NativeWadL73RecoveryReview.sav'
    l72=profile/'Saved/SaveGames/NativeWadCampaignL72Review.sav'
    recovery_state=TaggedSave(recovery.read_bytes()).state();arrival=TaggedSave(l72.read_bytes()).state()
    for state,mapname in [(recovery_state,'/Game/Maps/L73'),(arrival,'/Game/Maps/L72')]:
        need(state['map']==mapname and state['health']>0 and state['active_quest']==5 and state['class']==8
            and state['slot']==0 and state['name']==initial['name'],'Recovery/L72 actual named live state differs')
    raw=a.log.read_bytes();text=raw.decode('utf-8-sig')
    need(not re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|defeated the player|player was defeated|Campaign defeat at|Defeat recorded',text,re.I),'Actual native failure/fatal/defeat')
    markers=['Restored WAD checkpoint in /Game/Maps/L73.',
        "Verified L73's third original flight potion beyond the chair.",
        "Verified L73's three plates raise gate 118 through all three heights.",
        'Verified L73 flight expires before the rolling boulder lane.',
        "Verified L73's boulder clears the return route.",
        "Verified L73's recovery-wing approach door.",
        "Verified L73's source teleporter reaches the recovery wing.",
        "Verified L73's source recovery sector restores health.",
        'Verified campaign arrival at L72.',
        'Collected WAD item type 918. Count 1.',
        'Verified the original L72 Wand of Disintegration pickup.',
        'Verified campaign quest 5 turn-in: 75 gold, 0 experience.']
    for marker in markers:need(marker in text,'Missing actual native marker: '+marker)
    indices=[text.index(x) for x in markers];need(indices==sorted(indices),'Physical puzzle/expiry/return/turn-in chronology differs')
    need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'Native semantic finish missing')
    # The earlier checkpoint actually traverses the newly enabled airborne phase.
    # Admission is not a successful spell/use: require a later normal paid outcome.
    expiry=text.index('Verified L73 flight expires before the rolling boulder lane.')
    ward_markers=list(re.finditer(r'L73 airborne transit admits owned Spirit Shield input at point (\d+): HP (\d+), mana (\d+), piercing power (-?\d+), ward remaining (-?[\d.]+)\.',text))
    heal_markers=list(re.finditer(r'L73 airborne transit admits owned healing input at point (\d+): HP (\d+), mana (\d+), supply (\d+), carried (\d+)\.',text))
    ward_pairs=[];heal_pairs=[]
    for marker in ward_markers:
        need(int(marker[2])>0 and int(marker[3])>=0,'Invalid actual airborne ward admission')
        paid=re.search(r'LogTemp: Display: Cast Spirit Shield for 1000 mana\.',text[marker.end():expiry]) if marker.end()<expiry else None
        if paid:ward_pairs.append({'admission':marker.group(),'laterPaidSuccess':paid.group(),'sameExactCastIdentityClaimed':False})
    for marker in heal_markers:
        need(int(marker[2])>0 and int(marker[4]) in (800,801,802) and int(marker[5])>0,'Invalid actual owned airborne healing admission')
        paid=re.search(r'Used WAD item '+re.escape(marker[4])+r'\. Health (\d+) -> (\d+)',text[marker.end():expiry]) if marker.end()<expiry else None
        if paid:
            need(int(paid[2])>int(paid[1]),'Later paid owned healing did not restore health')
            heal_pairs.append({'admission':marker.group(),'laterPaidUse':paid.group(),'sameExactUseIdentityClaimed':False})
    need(ward_pairs or heal_pairs,'No new airborne-transit admission paired with a later normal paid successful cast or owned healing use before expiry')
    body_admissions=[x for x in text.splitlines() if 'L73 door18 clears actual capsule/melee-ray blocker' in x]
    door_probe_lines=[x for x in text.splitlines() if 'L73 door18 approach probe:' in x]

    town_lines=[x for x in text.splitlines() if 'LogLoad: LoadMap: /Game/Maps/WadTown' in x]
    need(town_lines,'Missing actual Town handoff');xp_match=re.search(r'(?:\?|&)WadXP=(\d+)',town_lines[-1]);need(xp_match is not None,'Town handoff XP not recorded')
    need(final['xp']==int(xp_match[1]),'Zero-XP quest reward changed XP after actual Town handoff')
    logical_path=profile/'Saved/LogicalCampaignViewport.json';logical=read(logical_path)
    need(all(logical.get(k) is True for k in ('logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored'))
        and logical.get('rendered_frame_proof') is False and logical.get('rhi_initializations')==0
        and logical.get('ownership_checks',0)>0 and logical.get('error')=='','Logical viewport lifecycle failed')
    observations={'successfulSpiritShieldCasts':text.count('LogTemp: Display: Cast Spirit Shield for 1000 mana.'),
        'ownedHealingUseLines':[line for line in text.splitlines() if re.search(r'Used WAD item (800|801|802)\.',line)],
        'flightUseLines':[line for line in text.splitlines() if 'Used WAD flight item 805' in line],
        'expirySurvived':True,
        'airborneWardInputAdmissions':[m.group() for m in ward_markers],
        'airborneHealingInputAdmissions':[m.group() for m in heal_markers],
        'airborneWardLaterPaidSuccessPairs':ward_pairs,'airborneHealingLaterPaidUsePairs':heal_pairs,
        'bothAirborneBranchesExercised':bool(ward_pairs and heal_pairs),
        'actualDoor18BlockerAdmissions':body_admissions,'door18ProbeLines':door_probe_lines,
        'doorBodyQualification':'Normal door traversal remains required. An earlier start may change which live body obstructs the door; no specific old source203 health, mandatory encounter, unlogged kill or resistance-adjusted damage is inferred.',
        'qualification':'Actual original FlightEnded completion still requires no remaining flight and grounded movement. New airborne input markers and subsequent normal paid outcomes are separately recorded. An input marker alone is not a successful spell/use, paired lines do not identify an exact transaction, and continuous airborne resistance/healing uptime or the prior lethal owner/mask is not inferred. A branch that never met its trigger remains unexercised.'}
    inputs=[(a.log,'NativeLog.log.gz'),(source,ALIAS+'.sav.gz'),(actual_all,'ActualTransit-AllPotions.sav.gz'),(origin_path,'SourcePaladin08-Invocation.json.gz'),(failed_path,'SourcePaladin08-FailedShippingReport.json.gz'),(recovery,recovery.name+'.gz'),(l72,l72.name+'.gz'),
        (final_path,final_path.name+'.gz'),(invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),
        (a.snapshot,'Editor81-SourceInputs.json.gz'),(logical_path,'LogicalCampaignViewport.json.gz'),
        (a.source_code,'LoadedGameplayReview.cpp.gz'),(a.logical_source,'LoadedLogicalCampaignViewport.cpp.gz'),(ROOT/QUEST,'OriginalQUEST5.INI.gz')]
    # Preserve available best-effort progress without treating it as continuous
    # coverage or replacing required native action/outcome markers.
    progress_rows=[];history=proof/'Progress.jsonl'
    if history.exists():
        for line in history.read_text(encoding='utf-8-sig').splitlines():
            if line.strip():progress_rows.append(json.loads(line))
        inputs.append((history,'Progress.jsonl.gz'))
    progress_summary=process.get('progressCapture',{})
    need(progress_summary.get('continuousCoverageClaimed') is False,'Unexpected continuous progress claim')
    need(progress_summary.get('snapshots',0)==len(progress_rows),'Periodic snapshot count differs')
    need(all(not(proof/name).exists() for _,name in inputs),'Exclusive archive output already exists')
    files=[]
    for path,name in inputs:
        data=path.read_bytes();compressed=gzip.compress(data,mtime=0)
        with(proof/name).open('xb') as stream:stream.write(compressed)
        files.append({'source':str(path),'archive':name,'sha256':sha(data),'archiveSha256':sha(compressed),'bytes':len(data)})
    result={'schema':1,'passed':True,'complete':True,
        'scope':'Actual earned RC17 Paladin08 earlier Potions checkpoint transit through L73/L72 and normal Q5 Town return only. Not fresh campaign, whole Q5, rendered acceptance or reversal of the original failed run.',
        'freshCampaignClaimed':False,'wholeQuest5Claimed':False,'rendered':False,'sourceFailedCampaignRemainsFailed':True,
        'sourceAliasSha256':PIN,'prelaunchLoadedAliasSha256':PIN,'recordedLoadedModuleSha256':module,
        'sourceSnapshotSha256':sha(a.snapshot.read_bytes()),'routeSourceSha256':sha(code_bytes),'logicalSourceSha256':sha(logical_bytes),
        'originalSavesPreserved':True,'nativeExitCode':0,'logicalReport':logical,'initial':initial,'recovery':recovery_state,'l72Arrival':arrival,'final':final,
        'initialOwnedEffects':initial_options['WadOwnedEffects'],'actualAllPotionsAfterTransit':all_state,'sourceCampaign':'Loop13-Shipping-Paladin-20261217-08','sourceCampaignOriginSha256':sha(origin_path.read_bytes()),'sourceFailedReportSha256':sha(failed_path.read_bytes()),'objectiveType':918,'objectiveConsumed':True,'rewardGold':75,'rewardXP':0,'originalQuestSourceSha256':sha(quest_bytes),
        'observations':observations,'nativeMarkers':markers,'progressCapture':progress_summary,'periodicSnapshotRows':len(progress_rows),'files':files}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'acceptance':str(output),'walletBefore':initial['wallet'],'walletAfter':final['wallet'],'health':final['health'],'archives':len(files)},indent=2))
if __name__=='__main__':
    try:main()
    except(OSError,ValueError,KeyError,TypeError,struct.error,StopIteration) as error:
        print('Acceptance rejected: '+str(error),file=sys.stderr);sys.exit(1)
