#!/usr/bin/env python3
"""Prepare until root confirms completion. Archive earned L52Current01 only.
Default --scope q4 accepts L52->L41->L44->Town4. --scope l52 accepts only
the completed L52 leg backed by its actual L41 entry save; any later failure
remains unaccepted. No Unreal launches, profile mutations or fresh-run claim.
"""
import argparse,datetime as dt,gzip,hashlib,json,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPriestL52Current01'
ALIAS='NativeWadCampaignL52Review'
PIN='2fc0c7292e6887c6d071f98eac42813a366895c0c47c870481a8101f4cb7df26'
SOURCE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp'

def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(raw):return hashlib.sha256(raw).hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def utc(s):
    v=dt.datetime.fromisoformat(s.replace('Z','+00:00'));need(v.tzinfo is not None,'Missing timezone');return v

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
    def gate94(self):
        fields=self.archived_level('/Game/Maps/L52')
        typ,n,f,i=fields['SectorHeights'];need(typ=='MapProperty','Wrong sector map')
        removed,count=struct.unpack_from('<ii',self.raw,i);i+=8
        need(removed==0 and 0<count<5000 and 8+count*20==n,'Unexpected native FVector2D sector map layout')
        found=None
        for _ in range(count):
            sector,floor,ceiling=struct.unpack_from('<idd',self.raw,i);i+=20
            if sector==94:found=[floor,ceiling]
        need(found is not None,'Archived L52 gate94 missing');return found

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--scope',choices=['q4','l52'],default='q4')
    p.add_argument('--evidence',type=Path,default=BASE/NAME)
    p.add_argument('--snapshot',type=Path,default=BASE/'Editor75-SourceInputs.json')
    p.add_argument('--log',type=Path,default=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log')
    p.add_argument('--module',type=Path,help='Optional immutable copy of actual loaded Editor75 DLL.')
    a=p.parse_args();proof=a.evidence;prefix='' if a.scope=='q4' else 'Scoped-L52-'
    output=proof/('Acceptance.json' if a.scope=='q4' else 'L52ScopedAcceptance.json')
    need(proof.name==NAME and not output.exists(),'Wrong identity/existing acceptance')
    invpath,exitpath=proof/'Invocation.json',proof/'ProcessExit.json';inv,process,snapshot=read(invpath),read(exitpath),read(a.snapshot)
    need(process.get('originalSavesPreserved') is True,'Original protection record failed')
    need(utc(process['finishedUtc'])>=utc(inv['startedUtc']),'Invalid process completion time')
    for k in ('pid','processId'):
        if k in process:need(process[k]==inv['pid'],'Exit PID mismatch')
    module=inv['moduleSha256'].lower();need(module==snapshot['modules']['AAOriginal'].lower() and re.fullmatch('[0-9a-f]{64}',module),'Loaded module/Editor75 mismatch')
    if a.module:need(sha(a.module.read_bytes())==module,'Immutable DLL copy differs')
    branch_hash=snapshot['files'][SOURCE];need(re.fullmatch('[0-9a-fA-F]{64}',branch_hash),'Missing consumed route source hash')
    args=inv['arguments'];need(f'/Game/Maps/L52?WadLoad={ALIAS}' in args and '-WadReviewNamedTactics' in args and '-nullrhi' in args and '-WadReviewLogicalCampaignViewport' in args,'Wrong actual earned logical L52 launch')
    need(any('AA.ExportNativeWadPortReview campaignl52chain ' in x for x in args),'Wrong campaign remainder mode')
    need(not any(re.search(r'(?i)Wad(?:Items|XP)=',x) for x in args),'Startup advancement')
    need(inv.get('loadedAlias')==ALIAS and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Prelaunch actual source alias differs')
    originals=inv['originalSaveHashes'];need(originals and len({x['Path'].lower() for x in originals})==len(originals),'Invalid protected originals')
    for row in originals:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Original changed: '+row['Path'])
    source=next(Path(row['Path']) for row in originals if Path(row['Path']).name==ALIAS+'.sav')
    initial=TaggedSave(source.read_bytes()).state();need(sha(source.read_bytes())==PIN and initial['map']=='/Game/Maps/L52' and initial['class']==4 and initial['slot']==0,'Wrong actual source identity')
    profile=Path(inv['profile']);need(profile.name==f'Loop13-{NAME}-ShippingRehearsal','Wrong isolated profile')
    clone=profile/'Saved/SaveGames'/(ALIAS+'.sav');need(sha(clone.read_bytes())==PIN,'Loaded L52 alias changed')
    entry=profile/'Saved/SaveGames/NativeWadCampaignL41Review.sav';entry_reader=TaggedSave(entry.read_bytes());arrived=entry_reader.state()
    need(arrived['map']=='/Game/Maps/L41' and arrived['health']>0 and arrived['class']==4 and arrived['slot']==0 and arrived['name']==initial['name'] and arrived['active_quest']==4,'No actual alive same-character L41 arrival checkpoint')
    gate=entry_reader.gate94();need(gate[1]==0,'L52 gate94 did not reset in actual L41 entry archived world')
    raw=a.log.read_bytes();text=raw.decode('utf-8-sig')
    first_l41=text.find('LogLoad: LoadMap: /Game/Maps/L41');need(first_l41>=0,'No actual L41 map travel')
    l52_text=text[:first_l41]
    failures=r'review failed|Fatal error|Unhandled Exception|Assertion failed|defeated the player|player was defeated|Campaign defeat at|Defeat recorded'
    need(not re.search(failures,l52_text,re.I),'Failure before completing L52')
    l52_markers=["Verified L52's first plate opens the gate to Z25.","Verified L52's second plate opens the gate to Z50.","Verified L52's third plate opens the gate to Z75.","Verified L52's western gate knight.","Verified L52's eastern gate knight."]
    need(all(x in l52_text for x in l52_markers),'Missing actual source plates/196/197 knight outcomes')
    need(l52_text.count('Verified L52 timed gate crossing.')>=3,'Missing actual three-leg timed crossing')
    final_path=None;final=None
    if a.scope=='q4':
        need(type(process.get('observedExitCode')) is int and process['observedExitCode']==0 and process.get('timedOut') is False and process.get('forcedStop',False) is False,'Full remainder native process failed')
        need(not re.search(failures,text,re.I),'Full remainder native semantic failure')
        later=['LogLoad: LoadMap: /Game/Maps/L44','Collected WAD item type 380. Count 1.','Verified campaign quest 4 turn-in: 35 gold, 200000 experience.']
        need(all(x in text[first_l41:] for x in later),'Missing source Q4 remainder/objective/reward')
        need([text.index(x) for x in later]==sorted(text.index(x) for x in later),'Q4 travel/notes/reward chronology')
        need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'Missing actual native finish')
        final_path=profile/'Saved/SaveGames/NativeWadCampaignTown4Review.sav';final=TaggedSave(final_path.read_bytes()).state()
        need(final['map']=='/Game/Maps/WadTown' and final['class']==4 and final['slot']==0 and final['name']==initial['name'] and final['health']>0 and final['result_quest']==4,'Wrong/dead final named Town4 character/result')
        need(final['wallet']==initial['wallet']+3500 and 380 not in final['object_types'],'Actual saved source gold/objective consumption mismatch')
    logical_path=profile/'Saved/LogicalCampaignViewport.json';logical=read(logical_path) if logical_path.is_file() else None
    if a.scope=='q4':need(logical is not None,'Missing completed logical viewport cleanup')
    if logical is not None:
        need(all(logical.get(k) is True for k in ('logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored')) and logical.get('rendered_frame_proof') is False and logical.get('rhi_initializations')==0 and logical.get('ownership_checks',0)>0 and logical.get('error')=='','Logical lifecycle failed')
    inputs=[(a.log,'NativeLog.log.gz'),(source,ALIAS+'.sav.gz'),(entry,entry.name+'.gz'),(invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),(a.snapshot,'Editor75-SourceInputs.json.gz')]
    if final_path:inputs.append((final_path,final_path.name+'.gz'))
    if logical is not None:inputs.append((logical_path,'LogicalCampaignViewport.json.gz'))
    need(all(not(proof/(prefix+name)).exists() for _,name in inputs),'Archive exists')
    files=[]
    for path,name in inputs:
        data=path.read_bytes();compressed=gzip.compress(data,mtime=0);archive=prefix+name
        with(proof/archive).open('xb') as stream:stream.write(compressed)
        files.append({'source':str(path),'archive':archive,'sha256':sha(data),'archiveSha256':sha(compressed),'bytes':len(data)})
    result={'schema':1,'passed':True,'complete':True,'scope':('Earned L52->L41->L44->Town4 remainder, not a whole Q4 start or fresh campaign.' if a.scope=='q4' else 'Earned completed L52 leg only, backed by actual alive L41 arrival and reset archived L52 gate. Later Q4 outcome not accepted.'),
            'fullQ4RemainderAccepted':a.scope=='q4','freshCampaignClaimed':False,'rendered':False,'sourceAliasSha256':PIN,'sourceModuleSha256':module,'routeSourceSha256':branch_hash.lower(),
            'sourceSnapshotSha256':sha(a.snapshot.read_bytes()),'originalSavesPreserved':True,'initial':initial,'actualL41Arrival':arrived,'l52Gate94AtArrival':gate,
            'sourceKnightThings':[196,197],'actualTimedCrossingMarkers':l52_text.count('Verified L52 timed gate crossing.'),'l52Markers':l52_markers,
            'oldWaypointQualification':'All unchanged L52 route steps completed before actual L41 arrival; consumed Editor75 source hash binds original waypoint and tolerance semantics. No invented per-waypoint measurement or widened acceptance is asserted.',
            'final':final,'rewardGold':35 if final else None,'rewardXP':200000 if final else None,
            'normalLedgerQualification':'Native Q4 return guard validates source result, before/after XP and purse before logging turn-in; saved purse independently checks +3500. No separate Town transaction ledger is invented for this campaignl52chain mode.',
            'logicalCleanupVerified':logical is not None,'logicalReport':logical,'processExit':process,'laterNativeFailurePresent':bool(re.search(failures,text[first_l41:],re.I)),'files':files}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(output)

if __name__=='__main__':
    try:main()
    except(OSError,ValueError,KeyError,TypeError,struct.error,StopIteration) as error:
        print('Acceptance rejected: '+str(error),file=sys.stderr);sys.exit(1)
