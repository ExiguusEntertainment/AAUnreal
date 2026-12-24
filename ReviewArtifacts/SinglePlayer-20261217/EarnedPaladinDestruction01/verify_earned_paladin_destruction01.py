#!/usr/bin/env python3
"""Read-only earned Town5 preparation/funding through Q6 Town return verifier; no UE launch or save edits.
Creates Acceptance.json and archives exclusively only after root confirms native success.
This continuation does not reverse or replace the failed RC16 fresh Paladin07 campaign.
"""
import argparse,collections,datetime as dt,gzip,hashlib,json,re,struct,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
NAME='EarnedPaladinDestruction01'
ALIAS='NativeWadCampaignTown5Review'
PIN='0219302ca494a720ba698a453647f91d3d2dae0ce767a61c19c79278b8c9690b'
SOURCE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp'
LOGICAL_SOURCE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadLogicalCampaignViewport.cpp'
QUEST='Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC/QUEST6.INI'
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
                'wallet':100*integer('Gold',0)+integer('CopperRemainder',0),'bank':integer('BankCopper',0),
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

def equip(snapshot,kind):
    return [snapshot['objects'][i]['type'] if i>=0 else None for i in snapshot[kind]]

def ledger_proof(ledger,initial,replay_count,final):
    need(ledger.get('schema')==1 and ledger.get('enabled') is True and ledger.get('overflowed') is False,'Native ledger invalid/overflowed')
    rows=ledger['rows'];need(ledger['row_count']==len(rows) and rows,'Missing actual preparation trades')
    wallet,bank=initial['wallet'],initial['bank'];gap_rewards=0;wallet_net=bank_net=0;paid=withdrawn=bought=0
    purchases={};known_prices={246:10,800:150,801:300,362:150,358:300,361:800,370:450,813:400}
    for ordinal,row in enumerate(rows):
        need(row.get('ordinal')==ordinal and type(row.get('accepted')) is bool,'Malformed actual transaction ordinal/admission')
        before,after=row['before'],row['after'];action=row['action'];price=row['source_unit_price'];kind=row['type']
        need(type(price) is int and price>=0,'Invalid source price')
        for st in (before,after):
            need(st.get('metadata_valid') is True and st['wallet']>=0 and st['bank']>=0,'Invalid actual carried/cash state')
            for field in ('worn','jewelry'):
                need(all(type(i) is int and -1<=i<len(st['objects']) for i in st[field]),'Invalid equipment owner index')
        # Town snapshots may be separated only by actually observed Q1 rewards.
        gap=before['wallet']-wallet
        need(gap>=0 and gap%2000==0 and before['bank']==bank,'Unexplained cash/bank change between actual Town rows')
        gap_rewards+=gap
        if row['accepted'] is False:
            need(before==after,'A refused transaction changed actual ownership/cash')
        else:
            dw=after['wallet']-before['wallet'];db=after['bank']-before['bank']
            need(before['tier']==after['tier'],'Trade changed source stock progression')
            if action=='purchase':
                need(kind in known_prices and price==known_prices[kind] and row['bank_shop'] is False,'Unexpected source-priced preparation purchase')
                need(dw==-price and db==0 and row['selection']==kind,'Purchase money/selection differs')
                need(after['objects'][:-1]==before['objects'] and after['objects'][-1]=={'type':kind,'accessory':0,'recorded':False},'Purchase did not append one default owned item')
                need(row['item_count_after']==row['item_count_before']+1,'Purchase count not incremented')
                need(equip(before,'worn')==equip(after,'worn') and equip(before,'jewelry')==equip(after,'jewelry'),'Preparation changed worn source equipment')
                purchases[kind]=purchases.get(kind,0)+1;paid+=price;bought+=1
            elif action in ('withdraw','deposit'):
                need(row['bank_shop'] is True and kind==0 and price==[1000,100,10,1][row['selection']],'Bank used an invalid original denomination')
                sign=1 if action=='withdraw' else -1
                need(dw==sign*price and db==-sign*price and before['objects']==after['objects'],'Bank transfer changed cash/ownership incorrectly')
                if action=='withdraw':withdrawn+=price
            else:
                # The consumed preparation controller explicitly never sells or
                # invents funding via Inn actions. A changed policy needs review.
                raise ValueError('Unexpected accepted preparation action: '+action)
            wallet_net+=dw;bank_net+=db
        wallet,bank=after['wallet'],after['bank']
    need(gap_rewards==2000*replay_count,'Town-row gaps do not equal actual bounded Q1 funding rewards')
    need(ledger['net_wallet_delta']==wallet_net and ledger['net_bank_delta']==bank_net,'Native net transaction deltas differ')
    need(final['wallet']==wallet+10000 and final['bank']==bank,'Final saved 100-gold return or bank differs')
    owned=collections.Counter(x['type'] for x in rows[-1]['after']['objects'])
    need(all(owned[t]>=minimum for t,minimum in {801:1,361:14,370:6,813:2}.items()),'Actual final Store snapshot lacks source Q6 minimum supplies')
    return {'rows':len(rows),'purchases':purchases,'paid_copper':paid,'withdrawn_copper':withdrawn,
            'bought':bought,'post_preparation_wallet':wallet,'net_wallet_delta':wallet_net,'net_bank_delta':bank_net,
            'observed_funding_reward_copper':gap_rewards}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--evidence',type=Path,default=BASE/NAME)
    p.add_argument('--snapshot',type=Path,default=BASE/'Editor79-SourceInputs.json')
    p.add_argument('--log',type=Path,default=ROOT/f'Saved/Logs/SinglePlayer-20261217-{NAME}.log')
    p.add_argument('--source-code',type=Path,default=ROOT/SOURCE)
    p.add_argument('--logical-source',type=Path,default=ROOT/LOGICAL_SOURCE)
    p.add_argument('--lineage',type=Path,default=BASE/'EarnedPaladinL73Expiry03/Acceptance.json')
    a=p.parse_args();proof=a.evidence;output=proof/'Acceptance.json'
    need(proof.name==NAME and not output.exists(),'Wrong identity/existing acceptance')
    invpath,exitpath=proof/'Invocation.json',proof/'ProcessExit.json';inv,process,snapshot=read(invpath),read(exitpath),read(a.snapshot)
    need(type(process.get('observedExitCode')) is int and process['observedExitCode']==0 and process.get('timedOut') is False
         and process.get('originalSavesPreserved') is True,'Actual native exit/protection failed')
    if 'forcedStop' in process:need(process['forcedStop'] is False,'Forced native stop')
    need(utc(process['finishedUtc'])>=utc(inv['startedUtc']),'Invalid native process chronology')
    module=inv['moduleSha256'].lower();need(module==snapshot['modules']['AAOriginal'].lower(),'Recorded loaded module differs from Editor79 snapshot')
    need(inv['sourceCommit'].lower()==snapshot['head'].lower(),'Prelaunch source metadata differs')
    code_bytes=a.source_code.read_bytes();logical_bytes=a.logical_source.read_bytes()
    need(sha(code_bytes)==snapshot['files'][SOURCE].lower() and sha(logical_bytes)==snapshot['files'][LOGICAL_SOURCE].lower(),'Supplied consumed sources differ')
    code=code_bytes.decode('utf-8-sig');need('DestructionPreparation-journey.json' in code and 'NativeWadTownLedger::ValidateJson' in code,'Consumed native journey/ledger contract missing')
    opts=inv['arguments']
    for arg in [f'/Game/Maps/WadTown?WadLoad={ALIAS}','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewPaladin']:
        need(arg in opts,'Wrong earned launch: '+arg)
    need(any('AA.ExportNativeWadPortReview destructionpreparedchain ' in x for x in opts),'Wrong preparation mode')
    need(not any(re.search(r'(?i)Wad(?:Items|XP|Health|Mana|Attributes)=',x) for x in opts),'Startup advancement injected')
    need(inv.get('loadedAlias')==ALIAS and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Prelaunch actual Town5 differs')
    rows=inv['originalSaveHashes'];need(rows and len({x['Path'].lower() for x in rows})==len(rows),'Invalid original hash list')
    for row in rows:need(sha(Path(row['Path']).read_bytes())==row['Hash'].lower(),'Protected source save changed: '+row['Path'])
    source=next(Path(x['Path']) for x in rows if Path(x['Path']).name==ALIAS+'.sav')
    need(sha(source.read_bytes())==PIN,'Pinned original Town5 differs')
    lineage=read(a.lineage);need(lineage.get('passed') is True and lineage.get('complete') is True
        and lineage.get('freshCampaignClaimed') is False,'Earned source lineage not accepted/qualified')
    initial=TaggedSave(source.read_bytes()).state()
    need(initial['map']=='/Game/Maps/WadTown' and initial['class']==8 and initial['slot']==0 and initial['name']=='Campaign Paladin'
        and initial['wallet']==8546 and initial['bank']==0 and initial['xp']==622595 and initial['result_quest']==5 and initial['succeeded'] is True,'Pinned actual source identity/result differs')
    need(initial['name']==lineage['final']['name'] and initial['xp']==lineage['final']['xp'] and initial['wallet']==lineage['final']['wallet'],'Source save not tied to earned Expiry03 return')
    profile=Path(inv['profile']);need(profile.name==f'Loop13-{NAME}-ShippingRehearsal','Wrong isolated profile')
    clone=profile/'Saved/SaveGames'/(ALIAS+'.sav');need(sha(clone.read_bytes())==PIN,'Cloned loaded Town5 alias changed')
    final_path=profile/'Saved/SaveGames/NativeWadCampaignTown6Review.sav';canonical=profile/'Saved/SaveGames/NativeWadCharacter0.sav'
    need(not any(Path(x['Path']).name==final_path.name for x in rows),'Source already contained target Town6 alias')
    final_bytes=final_path.read_bytes();final=TaggedSave(final_bytes).state();canonical_bytes=canonical.read_bytes()
    need(canonical_bytes==final_bytes,'Actual canonical live save differs from actual final Town6 alias')
    need(final['map']=='/Game/Maps/WadTown' and final['class']==8 and final['slot']==0 and final['name']==initial['name']
        and final['health']>0 and final['active_quest']==-1 and final['result_quest']==6 and final['succeeded'] is True,'Actual final named Town6 ownership/result failed')
    need(956 not in initial['object_types'] and 956 not in final['object_types'],'Orb initial absence or consumed final ownership failed')
    raw=a.log.read_bytes();text=raw.decode('utf-8-sig')
    need(not re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|defeated the player|player was defeated|Campaign defeat at|Defeat recorded',text,re.I),'Actual native failure/fatal/defeat')
    replay_count=text.count('Verified campaign quest 1 turn-in: 20 gold, 0 experience.')
    need(0<=replay_count<=3,'Unbounded earlier-Q1 funding')
    need(text.count('Collected WAD item type 958. Count 1.')==replay_count,'Funding rewards lack their actual newly collected Q1 objectives')
    quest_bytes=(ROOT/QUEST).read_bytes();quest=quest_bytes.decode('latin1')
    sequence=[int(x) for x in re.findall(r'^mapnumber\s*=\s*(\d+)\s*$',quest,re.M)]
    need(sequence==[32,71,70,61,40] and re.search(r'^gold\s*=\s*100\s*$',quest,re.M)
        and re.search(r'^experience\s*=\s*350000\s*$',quest,re.M) and re.search(r'^questobj\s*=\s*956\s*$',quest,re.M)
        and re.search(r'^keepobj\s*=\s*FALSE\s*$',quest,re.M),'Original Destruction source rules differ')
    actual_maps=[int(x) for x in re.findall(r'LogLoad: LoadMap: /Game/Maps/L(\d+)(?:\?|\s|$)',text)]
    need(actual_maps==[25,20,60]*replay_count+sequence,'Actual source funding/final-quest map chronology differs')
    markers=['LogLoad: LoadMap: /Game/Maps/L32','LogLoad: LoadMap: /Game/Maps/L71',
             'LogLoad: LoadMap: /Game/Maps/L70','LogLoad: LoadMap: /Game/Maps/L61','LogLoad: LoadMap: /Game/Maps/L40',
             'Collected WAD item type 956. Count 1.','Verified campaign quest 6 turn-in: 100 gold, 350000 experience.',
             'Prepared Destruction journey completed through original Store purchases and exact Town returns; stopping after final Town return.']
    for marker in markers:need(marker in text,'Missing actual native marker: '+marker)
    positions=[text.index(x) for x in markers];need(positions==sorted(positions),'Original route/objective/final return chronology differs')
    need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'No native semantic finish')
    handoffs=[x for x in text.splitlines() if 'LogLoad: LoadMap: /Game/Maps/WadTown' in x]
    xp_match=re.search(r'(?:\?|&)WadXP=(\d+)',handoffs[-1]);need(xp_match is not None,'Final live Town handoff XP absent')
    need(final['xp']==int(xp_match[1])+350000,'Actual final 350000-XP reward differs')
    journey_path=proof/'DestructionPreparation-journey.json';journey=read(journey_path)
    need(journey.get('passed') is True and journey.get('complete') is True,'Native paid preparation-to-return journey failed')
    economics=ledger_proof(journey['town_transactions'],initial,replay_count,final)
    prep_path=proof/'Campaign-preparation.json';decisions=read(prep_path)['decisions'];need(decisions,'Preparation decisions absent')
    outer=[x for x in decisions if x['target_quest']==6];need(outer and outer[0]['completed_replays']==0
        and outer[0]['preparation']['wallet_copper']==8546 and outer[0]['preparation']['missing_cost_copper']==14550
        and outer[0]['preparation']['deficit_copper']==6004,'Actual initial budget differs')
    need(outer[-1]['state']==1 and outer[-1]['completed_replays']==replay_count and outer[-1]['preparation']['missing_cost_copper']==0
        and outer[-1]['preparation']['deficit_copper']==0,'Actual final preparation was not source-affordable Ready')
    need([x['completed_replays'] for x in outer]==list(range(replay_count+1))
        and all(x['state']==2 for x in outer[:-1]),'Outer funding target/replay identity changed')
    need([x['completed_replays'] for x in decisions if x['target_quest']==1]==list(range(replay_count)),
         'Each funding run lacks its actual normal Q1 preparation')
    need(sum(x['preparation']['paid_copper'] for x in decisions)==economics['paid_copper']
        and sum(x['preparation']['withdrawn_copper'] for x in decisions)==economics['withdrawn_copper']
        and sum(x['preparation']['items_bought'] for x in decisions)==economics['bought'],'Actual preparation summaries differ from actual money/owned ledger')
    for decision in decisions:
        need(decision['target_quest'] in [1,6] and decision['state'] in [1,2] and 0<=decision['completed_replays']<=3,'Invalid target/preparation decision')
        detail=decision['preparation']
        need(detail['missing_cost_copper']==sum(x['missing']*x['unit_price'] for x in detail['missing_items']),
             'Actual preparation missing-cost arithmetic differs')
        need(detail['deficit_copper']==max(0,detail['missing_cost_copper']-detail['wallet_copper']-detail['bank_copper']),
             'Actual preparation deficit differs from missing supplies and real funds')
    logical_path=profile/'Saved/LogicalCampaignViewport.json';logical=read(logical_path)
    need(all(logical.get(k) is True for k in ('logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored'))
        and logical.get('rendered_frame_proof') is False and logical.get('rhi_initializations')==0
        and logical.get('ownership_checks',0)>0 and logical.get('error')=='','Logical viewport lifecycle failed')
    saves=[]
    for map_id in sequence:
        path=profile/f'Saved/SaveGames/NativeWadCampaignL{map_id}Review.sav';state=TaggedSave(path.read_bytes()).state()
        need(state['map']==f'/Game/Maps/L{map_id}' and state['class']==8 and state['slot']==0 and state['name']==initial['name']
            and state['health']>0 and state['active_quest']==6,'Actual original-map entry save differs')
        saves.append((path,path.name+'.gz'))
    inputs=[(a.log,'NativeLog.log.gz'),(source,ALIAS+'.sav.gz'),(final_path,final_path.name+'.gz'),(canonical,canonical.name+'.gz'),
            (invpath,'Invocation.json.gz'),(exitpath,'ProcessExit.json.gz'),(a.snapshot,'Editor79-SourceInputs.json.gz'),
            (logical_path,'LogicalCampaignViewport.json.gz'),(journey_path,'DestructionPreparation-journey.json.gz'),
            (prep_path,'Campaign-preparation.json.gz'),(a.lineage,'SourceExpiry03-Acceptance.json.gz'),
            (a.source_code,'LoadedGameplayReview.cpp.gz'),(a.logical_source,'LoadedLogicalCampaignViewport.cpp.gz'),
            (ROOT/QUEST,'OriginalQUEST6.INI.gz')]+saves
    need(all(not(proof/name).exists() for _,name in inputs),'Exclusive archive output already exists')
    files=[]
    for path,name in inputs:
        data=path.read_bytes();packed=gzip.compress(data,mtime=0)
        with (proof/name).open('xb') as stream:stream.write(packed)
        files.append({'source':str(path),'archive':name,'sha256':sha(data),'archiveSha256':sha(packed),'bytes':len(data)})
    result={'schema':1,'passed':True,'complete':True,
        'scope':'Actual earned Expiry03 Town5 preparation through bounded normal Q1 funding if needed and original Destruction Q6 Town return only. Not fresh campaign, all-30-world acceptance, installer or rendered acceptance.',
        'freshCampaignClaimed':False,'all30WorldAcceptanceClaimed':False,'rendered':False,'sourceFailedRC16Paladin07RemainsFailed':True,
        'sourceLineageAcceptanceSha256':sha(a.lineage.read_bytes()),'sourceAliasSha256':PIN,'prelaunchLoadedAliasSha256':PIN,
        'recordedLoadedModuleSha256':module,'sourceSnapshotSha256':sha(a.snapshot.read_bytes()),'routeSourceSha256':sha(code_bytes),
        'logicalSourceSha256':sha(logical_bytes),'originalSavesPreserved':True,'nativeExitCode':0,
        'initial':initial,'final':final,'fundingReplays':replay_count,'actualQuest6Sequence':sequence,'actualMapLoads':actual_maps,
        'economics':economics,'preparationDecisions':decisions,'objectiveType':956,'objectiveConsumed':True,
        'rewardGold':100,'rewardXP':350000,'canonicalEqualsFinalAlias':True,'logicalReport':logical,
        'originalQuestSourceSha256':sha(quest_bytes),'nativeMarkers':markers,'files':files}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'acceptance':str(output),'replays':replay_count,'paidCopper':economics['paid_copper'],
                      'walletAfter':final['wallet'],'health':final['health'],'archives':len(files)}))

if __name__=='__main__':
    try:main()
    except (OSError,ValueError,KeyError,TypeError,struct.error,StopIteration,IndexError) as error:
        print('Acceptance rejected: '+str(error),file=sys.stderr);sys.exit(1)

