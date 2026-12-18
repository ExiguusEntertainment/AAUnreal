#!/usr/bin/env python3
"""Verify/archive actual EarnedPaladinL60Deferred01; never launch Unreal or mutate saves.
Scope is the actual RC15 Paladin06 failed-checkpoint remainder, not a fresh
campaign or a reversal of its failure. Writes all outputs exclusively.
"""
import argparse, datetime as dt, gzip, hashlib, json, re, struct, sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPaladinL60Deferred01'
ALIAS='NativeWadCampaignFailureReview.sav'
PIN='2c0541e236834e271954d9cf70fc18c3273ed81cd0fdddc61de899f824699e67'

def need(ok,message):
    if not ok: raise ValueError(message)
def sha(raw):return hashlib.sha256(raw).hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def utc(value):
    x=dt.datetime.fromisoformat(value.replace('Z','+00:00'));need(x.tzinfo is not None,'Missing timezone');return x

def save_state(raw):
    # Read-only UE5 complete-type tagged fields, bounded to Quest for its money.
    def fstring(i):
        count=struct.unpack_from('<i',raw,i)[0];i+=4
        need(0<count<1000000 and i+count<=len(raw),'Invalid FString')
        return raw[i:i+count-1].decode('utf-8'),i+count
    def type_tree(i):
        name,i=fstring(i);count=struct.unpack_from('<i',raw,i)[0];i+=4
        need(0<=count<16,'Invalid complete type tree')
        for _ in range(count):_,i=type_tree(i)
        return name,i
    def prop(name,start=0,end=None):
        needle=struct.pack('<i',len(name)+1)+name.encode()+b'\0'
        at=raw.find(needle,start,len(raw) if end is None else end);need(at>=0,'Missing tagged property '+name)
        kind,i=type_tree(at+len(needle));size,flags=struct.unpack_from('<iB',raw,i);i+=5
        need(size>=0 and i+size<=len(raw),'Invalid property extent')
        return kind,size,flags,i
    def string(name):
        kind,size,flags,i=prop(name);need(kind=='StrProperty','Wrong string type '+name);return fstring(i)[0]
    opts=dict(x.split('=',1) for x in string('PlayerOptions').split('?') if '=' in x)
    kind,size,flags,start=prop('Quest');need(kind=='StructProperty','Wrong Quest type')
    # UE5.6 UStruct delta serialization omits values identical to defaults
    # (Class.cpp2014-2024). FWadQuestProgress Gold and CopperRemainder both
    # explicitly default to zero (NativeWadCheckpoint.h230-234). Parse the
    # COMPLETE bounded Quest field stream before applying only those defaults;
    # never infer zero from a failed arbitrary byte search or truncated struct.
    quest_fields={}; cursor=start; end=start+size; terminated=False
    while cursor<end:
        field,cursor=fstring(cursor)
        if field=='None':
            need(cursor==end,'Unexpected bytes after Quest terminator')
            terminated=True;break
        typ,cursor=type_tree(cursor)
        need(cursor+5<=end,'Truncated Quest tag')
        n,f=struct.unpack_from('<iB',raw,cursor);cursor+=5
        # HasArrayIndex/Guid/Extensions require additional tag data. Reject
        # unsupported layouts rather than treating them as an absent purse.
        need((f & ~0x18)==0,'Unsupported Quest property-tag flags')
        need(n>=0 and cursor+n<=end and field not in quest_fields,'Invalid/duplicate Quest field')
        quest_fields[field]=(typ,n,f,cursor);cursor+=n
    need(terminated,'Quest struct missing final None tag')
    def qint(name):
        if name not in quest_fields:
            need(name in ('Gold','CopperRemainder'),'Unknown missing Quest default')
            return 0
        typ,n,f,i=quest_fields[name]
        need(typ=='IntProperty' and n==4 and f in (0,8),'Wrong Quest integer '+name)
        return struct.unpack_from('<i',raw,i)[0]
    gold,copper=qint('Gold'),qint('CopperRemainder')
    need(gold>=0 and 0<=copper<100,'Invalid saved purse')
    return {'level_package':string('LevelPackage'),'wallet_copper':100*gold+copper,
            'wallet_serialization':{'gold_present':'Gold' in quest_fields,'copper_present':'CopperRemainder' in quest_fields,'omitted_money_default':0},
            'health':int(opts['WadHealth']),'mana':int(opts['WadMana']),'xp':int(opts['WadXP']),
            'class':int(opts['WadClass']),'level':int(opts['WadLevel']),
            'name':bytes.fromhex(opts['WadNameHex']).decode(),'slot':int(opts['WadCharacterSlot']),
            'object_types':[int(x.split(':')[0]) for x in opts['WadObjectData'].split(';')[2].split(',') if x]}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--evidence',type=Path,default=BASE/NAME)
    p.add_argument('--snapshot',type=Path,default=BASE/'Editor73-SourceInputs.json')
    p.add_argument('--module',type=Path,help='Optional immutable copy of the actual loaded Editor73 module; the installed DLL may have been relinked after this run.')
    p.add_argument('--log',type=Path,default=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log')
    a=p.parse_args();proof=a.evidence;output=proof/'Acceptance.json'
    need(proof.name==NAME and not output.exists(),'Wrong evidence identity or existing acceptance')
    invpath,exitpath=proof/'Invocation.json',proof/'ProcessExit.json'
    inv,exit,snapshot=read(invpath),read(exitpath),read(a.snapshot)
    need(type(exit.get('observedExitCode')) is int and exit['observedExitCode']==0 and exit.get('timedOut') is False and exit.get('originalSavesPreserved') is True,'Actual native exit/protection failed')
    if 'forcedStop' in exit:need(exit['forcedStop'] is False,'Forced native stop')
    for key in ('pid','processId'):
        if key in exit:need(exit[key]==inv['pid'],'Exit identity mismatch')
    need(utc(exit['finishedUtc'])>=utc(inv['startedUtc']),'Completion predates launch')
    module=inv['moduleSha256'].lower()
    need(re.fullmatch(r'[0-9a-f]{64}',module) is not None and module==snapshot['modules']['AAOriginal'].lower(),'Recorded loaded module/Editor73 identity differs')
    if a.module is not None:
        need(sha(a.module.read_bytes())==module,'Supplied immutable module copy differs from loaded Editor73')
    branch_source='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp'
    branch_hash=snapshot['files'][branch_source]
    need(re.fullmatch(r'[0-9a-fA-F]{64}',branch_hash) is not None,'Editor73 guarded branch source hash missing')
    args=inv['arguments']
    need('/Game/Maps/L60?WadLoad=NativeWadCampaignFailureReview' in args and '-WadReviewNamedTactics' in args and '-WadReviewL60Rune7DeferredResume' in args and '-nullrhi' in args and '-WadReviewLogicalCampaignViewport' in args,'Wrong actual earned L60/logical/tactics launch')
    need(not any(re.search(r'(?i)Wad(?:Items|XP)=',x) for x in args),'Injected advancement')
    need(any('AA.ExportNativeWadPortReview campaignl60chain ' in x for x in args),'Wrong bounded route mode')
    rows=inv['originalSaveHashes'];need(rows and len({x['Path'].lower() for x in rows})==len(rows),'Invalid protected-save list')
    for row in rows:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected original changed: '+row['Path'])
    sources=[row for row in rows if Path(row['Path']).name==ALIAS]
    need(len(sources)==1 and sources[0]['Hash'].lower()==PIN,'Original actual RC15 Paladin06 failure alias differs')
    source=Path(sources[0]['Path']);source_bytes=source.read_bytes();need(sha(source_bytes)==PIN,'Pinned original changed')
    need(inv.get('loadedAlias')=='NativeWadCampaignFailureReview' and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Prelaunch loaded alias identity differs')
    profile=Path(inv['profile']);need(profile.name==f'Loop13-{NAME}-ShippingRehearsal','Wrong isolated earned profile')
    clone=profile/'Saved/SaveGames'/ALIAS;clone_bytes=clone.read_bytes()
    final=profile/'Saved/SaveGames/NativeWadCampaignTown1Review.sav';final_bytes=final.read_bytes()
    initial,last=save_state(source_bytes),save_state(final_bytes)
    need(sha(clone_bytes)==PIN,'Loaded failure alias was unexpectedly overwritten')
    need(315 not in initial['object_types'] and 315 not in last['object_types'],'Rune7 unexpectedly acquired during deferral remainder')
    need(initial['level_package']=='/Game/Maps/L60' and last['level_package']=='/Game/Maps/WadTown','Wrong actual source/final world')
    need(initial['class']==last['class']==8 and last['health']>0,'Final Paladin not alive')
    need(initial['name']==last['name']=='Campaign Paladin' and initial['slot']==last['slot']==0,'Wrong loaded named Paladin slot')
    need(last['wallet_copper']==initial['wallet_copper']+2000,'Final saved purse does not show exact normal 20-gold return')
    need(958 not in initial['object_types'] and 958 not in last['object_types'],'Objective unexpectedly owned before route or retained after turn-in')
    logical_path=profile/'Saved/LogicalCampaignViewport.json';logical=read(logical_path)
    for key in ('logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored'):
        need(logical.get(key) is True,'Logical viewport lifecycle failed: '+key)
    need(logical.get('rendered_frame_proof') is False and type(logical.get('rhi_initializations')) is int and logical['rhi_initializations']==0,'Unexpected rendering/RHI claim')
    need(logical.get('ownership_checks',0)>0 and logical.get('error')=='','Logical ownership/error contract failed')
    raw=a.log.read_bytes();text=raw.decode('utf-8-sig')
    need(not re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|defeated the player|player was defeated|Campaign defeat at|Defeat recorded',text,re.I),'Native failure/fatal/defeat')
    markers=["Verified L60's five statues raise the original crossing.",'Verified L60 exposed crossing return.',
             'Collected WAD item type 958. Count 1.','Verified campaign quest 1 turn-in: 20 gold, 0 experience.']
    for marker in markers:need(marker in text,'Missing actual native marker: '+marker)
    need([text.index(x) for x in markers]==sorted(text.index(x) for x in markers),'Crossing/objective/turn-in chronology')
    need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'Missing native finish log')
    restore='Restored WAD checkpoint in /Game/Maps/L60.'
    resave='Saved WAD checkpoint in /Game/Maps/L60.'
    need(restore in text and text.index(restore)<text.index(markers[0]),'Missing actual failure-checkpoint restore chronology')
    resume='Earned L60 continuation resumes only physical Walk 58 after the archived sixteen-input optional Rune 7 failure; no supplies, rune, healing or completed objective granted.'
    need(resume in text and text.index(resume)<text.index(markers[0]),'Missing guarded actual physical Walk58 continuation')
    # Editor73 emits this general gate report only when its unrelated L30
    # observer was armed. The exact guarded resume log + hashed source branch
    # is required above; never fabricate a missing numeric counter report.
    gate_path=proof/'GateObservation.json';gate=read(gate_path) if gate_path.is_file() else None
    if gate is not None:
        need(gate.get('route_passed') is True and gate.get('route_failure')=='' and gate.get('l60_optional_rune7_deferrals')==1,'Existing native deferral/route report invalid')
    new_lava_inputs=len(re.findall(r'L60 ordinary Lavawalk cast input \d+',text))
    need(new_lava_inputs==0,'Unexpected new Lavawalk attempt sequence in navigation-only remainder')
    inputs=[(a.log,'NativeLog.log.gz'),(source,ALIAS+'.gz'),(final,final.name+'.gz'),
            (invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),(a.snapshot,'Editor73-SourceInputs.json.gz'),(logical_path,'LogicalCampaignViewport.json.gz')]
    if gate is not None:inputs.append((gate_path,'GateObservation.json.gz'))
    need(all(not(proof/name).exists() for _,name in inputs),'Archive already exists')
    files=[]
    for path,name in inputs:
        data=path.read_bytes();compressed=gzip.compress(data,mtime=0)
        with(proof/name).open('xb') as stream:stream.write(compressed)
        files.append({'source':str(path),'archive':name,'bytes':len(data),'sha256':sha(data),'archiveSha256':sha(compressed)})
    result={'schema':1,'passed':True,'complete':True,'name':NAME,
            'scope':'Actual RC15 Paladin06 failed-checkpoint L60 remainder resumes only the existing physical Walk58, defers optional Rune7, and completes normal mainquest/Town1 via logical Engine viewport. Not whole Q1, fresh campaign, rendered acceptance, sixteen new cast attempts or Rune7 acquisition; source failed campaign remains failed.',
            'originalSavesPreserved':True,'nativeExitCode':0,'rendered':False,'logicalViewport':True,'logicalViewportReport':logical,'prelaunchLoadedAliasSha256':inv['loadedAliasInitialSha256'].lower(),'sourceAliasSha256':PIN,
            'sourceModuleSha256':module,'sourceSnapshotSha256':sha(a.snapshot.read_bytes()),'guardedBranchSource':branch_source,'guardedBranchSourceSha256':branch_hash.lower(),'checkoutCommit':inv['sourceCommit'],
            'moduleIdentityBasis':'Recorded loaded-module hash in this invocation matches immutable Editor73 source-input snapshot; no claim that a later relinked installed DLL still has that hash.',
            'initial':initial,'final':last,'reward_gold':20,'reward_xp':0,
            'post_run_clone_ready_sha256':sha(clone_bytes),
            'post_run_clone_note':'The actual loaded failure alias remains byte-identical to its recorded prelaunch hash. Only QA navigation index resumes; the source failed campaign remains failed.',
            'objectiveProof':'Actual normal Necklace pickup958 count1, followed by native quest1 turn-in and Necklace-free final inventory; source/final saves both lack958, matching consumption after pickup.',
            'provenanceLimit':'Invocation recorded the prelaunch loaded failure-alias hash, independently matched to the protected original and unchanged post-run clone.',
            'nativeMarkers':markers+[resume],'nativeGateObservation':gate,
            'numericDeferralCounterClaimed':gate is not None,
            'gateReportQualification':('Actual Editor73 gate report archived.' if gate is not None else
                'No GateObservation report: Editor73 gates that report on the unrelated L30 observer. Exact guarded Walk58 resume log, pinned source/current alias and Editor73 source snapshot establish the actual branch; no numeric counter report or sixteen new casts are claimed.'),
            'newLavawalkInputs':new_lava_inputs,'rune7StillMissing':True,'freshCampaignClaimed':False,'files':files}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'output':str(output),'wallet_before':initial['wallet_copper'],'wallet_after':last['wallet_copper'],'health':last['health'],'xp':last['xp'],'archives':len(files)},indent=2))

if __name__=='__main__':
    try:main()
    except(OSError,ValueError,KeyError,TypeError,struct.error) as error:
        print('Acceptance rejected: '+str(error),file=sys.stderr);sys.exit(1)
