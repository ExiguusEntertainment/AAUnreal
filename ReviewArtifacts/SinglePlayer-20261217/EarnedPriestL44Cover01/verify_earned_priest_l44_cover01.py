#!/usr/bin/env python3
"""Verify/archive actual earned Priest L44Cover01 only, not whole Q4 or fresh."""
import argparse,datetime as dt,gzip,hashlib,json,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPriestL44Cover01'
ALIAS='NativeWadCampaignL44Review'
PIN='3a237648b6b17a003ef3bb40278169b9c329f9954e55912fdcebddc303496908'
SOURCE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp'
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
    p.add_argument('--evidence',type=Path,default=BASE/NAME)
    p.add_argument('--snapshot',type=Path,default=BASE/'Editor76-SourceInputs.json')
    p.add_argument('--log',type=Path,default=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log')
    p.add_argument('--source-code',type=Path,default=ROOT/SOURCE)
    p.add_argument('--module',type=Path,help='Optional immutable loaded Editor76 DLL copy.')
    a=p.parse_args();proof=a.evidence;output=proof/'Acceptance.json'
    need(proof.name==NAME and not output.exists(),'Wrong identity/existing acceptance')
    invpath,exitpath=proof/'Invocation.json',proof/'ProcessExit.json'
    inv,process,snapshot=read(invpath),read(exitpath),read(a.snapshot)
    need(type(process.get('observedExitCode')) is int and process['observedExitCode']==0 and process.get('timedOut') is False and process.get('originalSavesPreserved') is True,'Actual native exit/protection failed')
    if 'forcedStop' in process:need(process['forcedStop'] is False,'Forced native stop')
    for k in ('pid','processId'):
        if k in process:need(process[k]==inv['pid'],'Exit PID mismatch')
    need(utc(process['finishedUtc'])>=utc(inv['startedUtc']),'Invalid exit chronology')
    module=inv['moduleSha256'].lower();need(module==snapshot['modules']['AAOriginal'].lower(),'Loaded module/Editor76 differs')
    if a.module:need(sha(a.module.read_bytes())==module,'Immutable loaded DLL differs')
    code_bytes=a.source_code.read_bytes();need(sha(code_bytes)==snapshot['files'][SOURCE].lower(),'Supplied actual source bytes differ from Editor76 snapshot')
    code=code_bytes.decode('utf-8-sig')
    need(re.search(r'const FCampaignAction Campaign44\[\]\s*=\s*\{\s*\{ECampaignAction::Rejuvenate,\s*\{0,\s*0,\s*3200\}\},\s*\{ECampaignAction::ManaAtLeast,\s*\{0,\s*0,\s*4300\}\}',code),'Consumed L44 entrance health3200/mana4300 action contract differs')
    opts=inv['arguments'];need(f'/Game/Maps/L44?WadLoad={ALIAS}' in opts and '-nullrhi' in opts and '-WadReviewLogicalCampaignViewport' in opts and '-WadReviewNamedTactics' in opts,'Wrong earned logical launch')
    need(any('AA.ExportNativeWadPortReview campaignl44chain ' in x for x in opts),'Wrong bounded L44 route')
    need(not any(re.search(r'(?i)Wad(?:Items|XP)=',x) for x in opts),'Injected startup advancement')
    need(inv.get('loadedAlias')==ALIAS and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Actual prelaunch source alias differs')
    rows=inv['originalSaveHashes'];need(rows and len({x['Path'].lower() for x in rows})==len(rows),'Invalid original hash list')
    for row in rows:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected original changed: '+row['Path'])
    source=next(Path(x['Path']) for x in rows if Path(x['Path']).name==ALIAS+'.sav')
    need(sha(source.read_bytes())==PIN,'Pinned actual source changed')
    initial=TaggedSave(source.read_bytes()).state();profile=Path(inv['profile'])
    need(profile.name==f'Loop13-{NAME}-ShippingRehearsal','Wrong isolated profile')
    clone=profile/'Saved/SaveGames'/(ALIAS+'.sav');need(sha(clone.read_bytes())==PIN,'Loaded source alias changed')
    final_path=profile/'Saved/SaveGames/NativeWadCampaignTown4Review.sav';final=TaggedSave(final_path.read_bytes()).state()
    need(initial['map']=='/Game/Maps/L44' and initial['class']==final['class']==4 and initial['slot']==final['slot']==0 and initial['name']==final['name'],'Loaded/final named Priest differs')
    need(initial['active_quest']==4 and final['map']=='/Game/Maps/WadTown' and final['health']>0 and final['result_quest']==4 and final['succeeded'] is True,'Actual Q4 Town result differs')
    need(final['wallet']==initial['wallet']+3500,'Actual saved 35-gold reward arithmetic differs')
    need(380 not in initial['object_types'] and 380 not in final['object_types'],'Source/final Notes ownership differs')
    raw=a.log.read_bytes();text=raw.decode('utf-8-sig')
    need(not re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|defeated the player|player was defeated|Campaign defeat at|Defeat recorded',text,re.I),'Actual native semantic failure/fatal/defeat')
    markers=['Restored WAD checkpoint in /Game/Maps/L44.','Cast Frost Coat for 1000 mana.','Cast Insulate for 1000 mana.','Collected WAD item type 380. Count 1.','Verified campaign quest 4 turn-in: 35 gold, 200000 experience.']
    for marker in markers:need(marker in text,'Missing actual native marker: '+marker)
    need(text.index(markers[0])<text.index(markers[1])<text.index(markers[3])<text.index(markers[4]) and text.index(markers[2])<text.index(markers[3]),'Restore/ward/notes/reward chronology differs')
    need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'Missing actual native finish')
    town_lines=[x for x in text.splitlines() if 'LogLoad: LoadMap: /Game/Maps/WadTown' in x]
    need(town_lines,'Missing actual Town handoff');xp_match=re.search(r'(?:\?|&)WadXP=(\d+)',town_lines[-1]);need(xp_match is not None,'Town handoff XP not recorded')
    xp_before=int(xp_match[1]);need(final['xp']==xp_before+200000,'Actual saved reward XP is not exact +200000 from native Town handoff')
    logical_path=profile/'Saved/LogicalCampaignViewport.json';logical=read(logical_path)
    need(all(logical.get(k) is True for k in ('logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored')) and logical.get('rendered_frame_proof') is False and logical.get('rhi_initializations')==0 and logical.get('ownership_checks',0)>0 and logical.get('error')=='','Logical lifecycle failed')
    first_ward=next(x for x in text.splitlines() if 'LogTemp: Display: Cast Frost Coat for 1000 mana.' in x)
    inputs=[(a.log,'NativeLog.log.gz'),(source,ALIAS+'.sav.gz'),(final_path,final_path.name+'.gz'),(invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),(a.snapshot,'Editor76-SourceInputs.json.gz'),(logical_path,'LogicalCampaignViewport.json.gz'),(a.source_code,'LoadedGameplayReview.cpp.gz')]
    need(all(not(proof/name).exists() for _,name in inputs),'Archive output exists')
    files=[]
    for path,name in inputs:
        data=path.read_bytes();compressed=gzip.compress(data,mtime=0)
        with(proof/name).open('xb') as stream:stream.write(compressed)
        files.append({'source':str(path),'archive':name,'sha256':sha(data),'archiveSha256':sha(compressed),'bytes':len(data)})
    result={'schema':1,'passed':True,'complete':True,'scope':'Actual earned Priest13/L52Current01 L44-entry remainder to normal Q4 Town return only. Not whole Q4, fresh campaign or rendered acceptance.',
            'sourceAliasSha256':PIN,'prelaunchLoadedAliasSha256':PIN,'sourceModuleSha256':module,'routeSourceSha256':sha(code_bytes),'sourceSnapshotSha256':sha(a.snapshot.read_bytes()),
            'originalSavesPreserved':True,'nativeExitCode':0,'rendered':False,'logicalReport':logical,'initial':initial,'final':final,'rewardGold':35,'rewardXP':200000,'actualTownHandoffXP':xp_before,
            'restBeforeWardEvidence':{'entranceHealthTarget':3200,'entranceManaTarget':4300,'initialSavedMana':initial['mana'],'firstActualFrostLog':first_ward,
              'basis':'Hashed Editor76 route requires its original health3200/mana4300 actions before advancing to walk/ward handling. Actual restore then first Frost and later complete route are logged.',
              'directRestManaTimelineRecorded':False,'qualification':'No periodic pre-ward mana-vitals log exists. Later point20 MP4512 is after rest, walking, flight and wards and is not used as a direct pre-ward measurement.'},
            'actualWardCasts':{'FrostCoat':text.count('LogTemp: Display: Cast Frost Coat for 1000 mana.'),'Insulate':text.count('LogTemp: Display: Cast Insulate for 1000 mana.')},
            'wardQualification':'Actual successful source spell casts verified; no unrecorded continuously active resistance-duration timeline is claimed.',
            'normalLedgerQualification':'Saved initial-to-final purse independently verifies +3500; actual native Town handoff-to-final XP independently verifies +200000; source Q4 guards and Notes380 pickup/removal prove normal result. Total final gold is not mistaken for reward amount.',
            'nativeMarkers':markers,'freshCampaignClaimed':False,'wholeQ4Claimed':False,'files':files}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'acceptance':str(output),'initialMana':initial['mana'],'walletBefore':initial['wallet'],'walletAfter':final['wallet'],'xpBeforeReward':xp_before,'xpAfterReward':final['xp'],'health':final['health'],'archives':len(files)},indent=2))

if __name__=='__main__':
    try:main()
    except(OSError,ValueError,KeyError,TypeError,struct.error,StopIteration) as error:
        print('Acceptance rejected: '+str(error),file=sys.stderr);sys.exit(1)
