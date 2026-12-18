#!/usr/bin/env python3
"""Verify/archive actual EarnedPriestL60OwnedRune01; never launch Unreal or mutate saves.
Scope is one earned L60 owned-rune revisit, not a fresh campaign or a reversal
of the original source campaign outcome. Writes Acceptance.json and gzip archives exclusively.
"""
import argparse, datetime as dt, gzip, hashlib, json, re, struct, sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPriestL60OwnedRune01'
ALIAS='NativeWadCampaignL60ReadyReview.sav'
PIN='8ebddb6f64ca442e58119f797c91b0699e478c40d51b79082a561d320653ddc2'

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
    p.add_argument('--snapshot',type=Path,default=BASE/'Editor76-SourceInputs.json')
    p.add_argument('--module',type=Path,help='Optional immutable loaded Editor76 DLL copy.')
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
    need(module==snapshot['modules']['AAOriginal'].lower(),'Recorded loaded module/Editor76 identity differs')
    if a.module:need(sha(a.module.read_bytes())==module,'Immutable loaded DLL copy differs')
    args=inv['arguments']
    need('/Game/Maps/L60?WadLoad=NativeWadCampaignL60ReadyReview' in args and '-WadReviewNamedTactics' in args and '-nullrhi' in args and '-WadReviewLogicalCampaignViewport' in args,'Wrong actual earned L60/logical/tactics launch')
    need(not any(re.search(r'(?i)Wad(?:Items|XP)=',x) for x in args),'Injected advancement')
    need(any('AA.ExportNativeWadPortReview campaignl60chain ' in x for x in args),'Wrong bounded route mode')
    rows=inv['originalSaveHashes'];need(rows and len({x['Path'].lower() for x in rows})==len(rows),'Invalid protected-save list')
    for row in rows:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected original changed: '+row['Path'])
    sources=[row for row in rows if Path(row['Path']).name==ALIAS]
    need(len(sources)==1 and sources[0]['Hash'].lower()==PIN,'Original actual Priest13 alias hash differs')
    source=Path(sources[0]['Path']);source_bytes=source.read_bytes();need(sha(source_bytes)==PIN,'Pinned original changed')
    need(inv.get('loadedAlias')=='NativeWadCampaignL60ReadyReview' and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Prelaunch loaded alias identity differs')
    profile=Path(inv['profile']);need(profile.name==f'Loop13-{NAME}-ShippingRehearsal','Wrong isolated earned profile')
    clone=profile/'Saved/SaveGames'/ALIAS;clone_bytes=clone.read_bytes()
    final=profile/'Saved/SaveGames/NativeWadCampaignTown1Review.sav';final_bytes=final.read_bytes()
    initial,last=save_state(source_bytes),save_state(final_bytes)
    replay_checkpoint=save_state(clone_bytes)
    need(all(replay_checkpoint[k]==initial[k] for k in ('level_package','class','xp','wallet_copper','object_types')),'Normal initial replay checkpoint changed stable source state')
    need(initial['level_package']=='/Game/Maps/L60' and last['level_package']=='/Game/Maps/WadTown','Wrong actual source/final world')
    need(initial['class']==last['class']==4 and last['health']>0,'Final Priest not alive')
    need(initial['name']==last['name']=='Loop9 Priest?' and initial['slot']==last['slot']==0,'Wrong loaded named Priest slot')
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
    detour_path=proof/'OptionalDetours.json';detour=read(detour_path)
    need(detour.get('route_passed') is True and detour.get('l60_optional_rune7_deferrals')==0 and detour.get('l60_owned_rune7_detours_skipped')==1 and detour.get('resumed_archived_deferral') is False,'Native owned-rune decision report differs')
    owned_marker='L60 retains actually owned Rune 7 and walks original return anchor 58 instead of repeating its optional lava room; all main quest checks remain.'
    need(owned_marker in text and text.index(owned_marker)<text.index(markers[0]),'Missing actual owned-rune physical Walk58 continuation')
    need(initial['object_types'].count(315)>0 and initial['object_types'].count(315)==last['object_types'].count(315),'Actually owned Rune7 not retained exactly')
    need('Collected WAD item type 315.' not in text and 'L60 ordinary Lavawalk cast input' not in text and 'Cast Lavawalk for' not in text,'Optional Rune7 pickup/Lavawalk was unexpectedly repeated')
    restore='Restored WAD checkpoint in /Game/Maps/L60.'
    resave='Saved WAD checkpoint in /Game/Maps/L60.'
    need(restore in text and resave in text and text.index(restore)<text.index(resave)<text.index(markers[0]),'Missing normal initial restore/resave chronology')
    inputs=[(a.log,'NativeLog.log.gz'),(source,ALIAS+'.gz'),(final,final.name+'.gz'),
            (invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),(a.snapshot,'Editor76-SourceInputs.json.gz'),(logical_path,'LogicalCampaignViewport.json.gz'),(detour_path,'OptionalDetours.json.gz')]
    need(all(not(proof/name).exists() for _,name in inputs),'Archive already exists')
    files=[]
    for path,name in inputs:
        data=path.read_bytes();compressed=gzip.compress(data,mtime=0)
        with(proof/name).open('xb') as stream:stream.write(compressed)
        files.append({'source':str(path),'archive':name,'bytes':len(data),'sha256':sha(data),'archiveSha256':sha(compressed)})
    result={'schema':1,'passed':True,'complete':True,'name':NAME,
            'scope':'Actual earned Priest13 L60-ready checkpoint revisit retains its already owned Rune7, physically walks the original return anchor and completes required statues/relic/normal Q1 Town return. Logical-only, not a whole Q1 start, fresh campaign, Rune7 acquisition or rendered proof.',
            'originalSavesPreserved':True,'nativeExitCode':0,'rendered':False,'logicalViewport':True,'logicalViewportReport':logical,'prelaunchLoadedAliasSha256':inv['loadedAliasInitialSha256'].lower(),'sourceAliasSha256':PIN,
            'sourceModuleSha256':module,'sourceSnapshotSha256':sha(a.snapshot.read_bytes()),'checkoutCommit':inv['sourceCommit'],
            'initial':initial,'final':last,'reward_gold':20,'reward_xp':0,
            'post_run_clone_ready_sha256':sha(clone_bytes),
            'post_run_clone_note':'The normal campaign route saves the same L60Ready slot at initial action2 (GameplayReview748). Its post-run hash is not a launch-copy hash. Stable class/XP/purse/objects match the pinned immutable source; restore then resave is independently logged.',
            'objectiveProof':'Actual normal Necklace pickup958 count1, followed by native quest1 turn-in and Necklace-free final inventory; source/final saves both lack958, matching consumption after pickup.',
            'provenanceLimit':'Invocation recorded the prelaunch loaded alias hash, which matches the pinned immutable original. Normal route resaves the same Ready alias; post-run clone hash is not the prelaunch hash.',
            'nativeMarkers':markers+[owned_marker],'optionalDetours':detour,'rune7OwnedBeforeAndAfter':True,'newRune7Pickups':0,'newLavawalkAttempts':0,'freshCampaignClaimed':False,'files':files}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'output':str(output),'wallet_before':initial['wallet_copper'],'wallet_after':last['wallet_copper'],'health':last['health'],'xp':last['xp'],'archives':len(files)},indent=2))

if __name__=='__main__':
    try:main()
    except(OSError,ValueError,KeyError,TypeError,struct.error) as error:
        print('Acceptance rejected: '+str(error),file=sys.stderr);sys.exit(1)
