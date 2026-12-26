#!/usr/bin/env python3
"""Independent actual Priest16 L12 arrival -> normal Town3 verifier; never launches UE.
--preflight is read-only. Acceptance archives exclusively after all assertions pass.
Cold earned replay is not fresh Shipping campaign proof; original Priest16 remains failed.
"""
import argparse,collections,datetime,gzip,hashlib,importlib.util,json,math,re,sys
sys.dont_write_bytecode=True
import oneclass_shipping_archive_common as c
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
ALIAS='NativeWadCampaignL12Review';PIN='cf4226258b694b88e241c6f665dc4631c624bd4d994e16f0153e28619d779de6'
SOURCE_ROOT=ROOT/'Saved/Loop13-Shipping-Priest-20261217-16ShippingRehearsalProfile/Saved/SaveGames'
CODEC=ROOT/'Saved/AgentWork/verify_earned_paladin_destruction03.py'
PRODUCER=ROOT/'Saved/AgentWork/run_earned_remainder_preflight.ps1'
SCHEMA=ROOT/'Saved/AgentWork/earned_priest_l12_recovery03_acceptance.schema.json'
COLLAPSE_FIXTURE='AAOriginal.WAD.Campaign.L12ActualScriptedCollapseRejoin'
AUTHORED_TURN_FIXTURE='AAOriginal.WAD.Campaign.L12ActualCollapseRejoinAuthoredTurn30Hz'
SECOND_SOURCE=ROOT/'Saved/Loop13-Shipping-Priest-20261217-17ShippingRehearsalProfile/Saved/SaveGames'/ (ALIAS+'.sav')
SECOND_FAILURE=ROOT/'ReviewArtifacts/Loop13-Shipping-Priest-20261217-17/FailureSummary.json'
QUEST=ROOT/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC/QUEST3.INI'
FAILURE=ROOT/'ReviewArtifacts/Loop13-Shipping-Priest-20261217-16/FailureSummary.json'
OLD_FOCUS=ROOT/'Saved/Loop13-Shipping-Priest-20261217-16ShippingRehearsalProfile/Saved/ShippingRehearsal/L12-focus.json'
spec=importlib.util.spec_from_file_location('l12_tagged_codec',CODEC);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def need(ok,msg):
    if not ok:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def utc(v):
    d=datetime.datetime.fromisoformat(v.replace('Z','+00:00'));need(d.tzinfo is not None,'Missing timezone');return d
def source_check():
    p=SOURCE_ROOT/(ALIAS+'.sav');need(sha(p)==PIN and p.stat().st_size==1786518,'Actual Priest16 L12 source bytes differ')
    state=m.TaggedSave(p.read_bytes()).state()
    expected={'map':'/Game/Maps/L12','class':4,'slot':0,'name':'Loop9 Priest?','health':3900,'mana':4214,'xp':306695,'level':5,'wallet':1566,'bank':0,'active_quest':3,'result_quest':2,'succeeded':True}
    need(all(state[k]==v for k,v in expected.items()),'Actual pinned source identity/resources/quest differ')
    need(955 not in state['object_types'] and 201 in state['object_types'],'Actual source objective/owned weapon differs')
    q=QUEST.read_text(encoding='latin1')
    for rule in [r'^gold\s*=\s*50\s*$',r'^experience\s*=\s*0\s*$',r'^questobj\s*=\s*955\s*$',r'^keepobj\s*=\s*FALSE\s*$']:
        need(re.search(rule,q,re.M),'Original QUEST3 source rule differs')
    sequence=[int(v) for v in re.findall(r'^mapnumber\s*=\s*(\d+)\s*$',q,re.M)];need(sequence==[231,75,10,12],'Original Q3 map sequence differs')
    failure=read(FAILURE);need(failure.get('passed') is False and failure.get('complete') is False and failure.get('observedDefeatCount')==1 and failure.get('map')=='L12' and failure.get('routePoint')==103,'Original fresh Priest16 failure differs')
    need(sha(SECOND_SOURCE)==PIN and SECOND_SOURCE.read_bytes()==p.read_bytes(),'Actual Priest16/Priest17 arrival equivalence differs')
    second_failure=read(SECOND_FAILURE);need(second_failure['passed'] is False and second_failure['complete'] is False and second_failure['observedDefeatCount']==1,'Original Priest17 fresh failure differs')
    return p,state,sequence
def metrics(v):
    keys=['sampled_combat_seconds','boss_requested_seconds','boss_contact_seconds','longest_other_target_seconds','peak_live_skeletons']
    need(all(type(v.get(k)) in (int,float) and math.isfinite(v[k]) and v[k]>=0 for k in keys),'Invalid L12 actual contact metrics')
    total=v['sampled_combat_seconds'];need(total>0 and v['boss_contact_seconds']<=total+1e-6 and v['boss_requested_seconds']<=total+1e-6,'Invalid L12 contact/sample bounds')
    return {**{k:v[k] for k in keys},'bossContactFraction':v['boss_contact_seconds']/total,'bossRequestedFraction':v['boss_requested_seconds']/total}

def ownership(before,after):
    need(0<=after['wallet']<=before['wallet'] and 0<=before['bank']==after['bank'] and after['xp']==before['xp'],'Retry ownership changed bank/XP or increased wallet')
    need(len(before['ammo'])==len(after['ammo'])==7 and all(type(a) is int and type(b) is int and 0<=b<=a for a,b in zip(before['ammo'],after['ammo'])),'Retry ammo ownership differs')
    a=c.object_counter(before['objects']);b=c.object_counter(after['objects']);need(not(b-a),'Retry created or changed accessory owner')
    need(all(count==0 for (kind,accessory,recorded),count in (a-b).items() if 300<=kind<=317),'Retry lost retained rune owner')

def recovery_check(report,journal,text):
    need(report['schema']==1 and report['route_passed'] is True and report['route_error']=='' and report['stopped'] is False and report['recovering'] is False and report.get('error','')=='','Actual earned retry/report is incomplete')
    need(all(report[k] is False for k in ['retry_memory_restored','source_grants','actor_teleports','regen_cheats']),'Retry report claims restoration or intervention')
    events=report['events'];need(type(report['total_limit']) is int and 0<report['total_limit']<=3 and len(events)<=report['total_limit'] and type(report['quest_limit']) is int and 0<report['quest_limit']<=3 and type(report['no_progress_limit']) is int and 0<=report['no_progress_limit']<=3,'Invalid actual retry limits')
    defeats=[x for x in journal if x.get('event')=='defeat_entry'];need(len(defeats)==len(events) and all(x['before_defeat_priming'] is True and x['health']==0 for x in defeats),'Journal actual deaths differ from retry events')
    prior=-1;counts=collections.Counter();identities={};completed=[]
    for row in events:
        need(row['quest']==3 and row['map']==row['resume_map']==12 and all(type(row[k]) is int and row[k]>=0 for k in ['run','pending_point']) and 1<=row['space_attempts']<=4,'Actual retry map/quest/pending point differs')
        need(all(re.fullmatch(r'[0-9A-Fa-f]+',row[k]) and int(row[k],16)>0 for k in ['world','pawn']),'Invalid actual same-world/pawn identity')
        need(row['revived'] is True and row['recovered'] is True and all(type(row[k]) in (int,float) and math.isfinite(row[k]) for k in ['defeated_at','revived_at','recovered_at']) and prior<=row['defeated_at']<=row['revived_at']<=row['recovered_at'],'Actual normal revival/recovery chronology differs')
        identity=tuple(row[k] for k in ['world','pawn','quest','run','map']);farthest,noprogress=identities.get(identity,(-1,0));expected=0 if farthest==-1 else 1 if row['pending_point']>farthest else 2
        need(row['progress']==expected,'Retry falsely claims authored route progress');noprogress=noprogress+1 if expected==2 else 0;counts[row['quest']]+=1
        need(noprogress<=report['no_progress_limit'] and counts[row['quest']]<=report['quest_limit'],'Actual bounded retry policy exceeded');identities[identity]=(max(farthest,row['pending_point']),noprogress)
        ownership(row['before'],row['after_defeat']);restored=dict(row['after_recovery']);need(restored['xp']>=row['after_defeat']['xp'],'Recovered XP moved backwards');restored['xp']=row['before']['xp'];ownership(row['before'],restored);ownership(restored,row['after_defeat'])
        prior=row['recovered_at'];completed.append(row)
    normalmarkers=re.findall(r'Campaign normal recovery complete at L12: actual drops retrieved and original equipment restored; resuming pending point (\d+) without a reload or puzzle reset\.',text)
    need(len(normalmarkers)==len(events) and [int(x) for x in normalmarkers]==[row['pending_point'] for row in events],'Actual native recovery/drop/equipment completion markers differ')
    requests=re.findall(r'Recovery requests owned Push 43 against actual capsule blocker (.+?), type (\d+), attempt (\d+)/12;',text)
    audit=report['last_recovery_push_attempts'];need(isinstance(audit,list) and len(audit)<=12,'Invalid last-recovery Push audit')
    for row in audit:
        need(type(row['confirmed']) is bool and type(row['motion_observed']) is bool and type(row['displacement']) in (int,float) and math.isfinite(row['displacement']) and row['displacement']>=0,'Invalid actual last-recovery Push effect observation')
        need(all(type(row[k]) is int and row[k]>=0 for k in ['mana_before','mana_immediate','mana_observed','casts_before','casts_immediate','casts_observed']),'Invalid actual last-recovery Push counters')
        if row['confirmed']:need(max(row['casts_immediate'],row['casts_observed'])>row['casts_before'],'Native confirmed Push lacks actual successful-cast counter increase')
        if row['motion_observed']:need(row['confirmed'] and row['displacement']>0,'Push motion lacks native cast/displacement')
    return {'actualDefeatCount':len(defeats),'actualRevivalCount':len(completed),'actualCompletedRecoveryCount':len(completed),'anyDefeatObserved':bool(defeats),'anyRevivalObserved':bool(completed),'anyCompletedRecoveryObserved':bool(completed),'pushRequestCount':len(requests),'anyPushRequestObserved':bool(requests),'pushRequests':[{'blocker':x[0],'sourceType':int(x[1]),'attempt':int(x[2])} for x in requests],'pushSuccessfulCastObserved':any(x['confirmed'] for x in audit),'pushMotionObserved':any(x['motion_observed'] for x in audit),'pushManaDecreaseObserved':any(x['confirmed'] and min(x['mana_immediate'],x['mana_observed'])<x['mana_before'] for x in audit),'lastRecoveryPushAttempts':audit,'pushQualification':'Requests and retained/entered rune43 are not successful casts. Counter/mana/motion observations cover only the last actual recovery because native FPush resets at each death; no all-recovery audit or event is invented. Absence of death/Push is valid chapter evidence but does not exercise the landing bug.','events':events,'retryLimits':{k:report[k] for k in ['total_limit','quest_limit','no_progress_limit']}}

def geometry_check(report,proof):
    last=report['last_recovery_geometry_rejoin'];retry_count=len(report['events'])
    events=report['geometry_rejoins'];need(isinstance(events,list),'Current retained geometry_rejoins aggregate is required even when empty')
    indices=[event['retry_event_index'] for event in events]
    need(all(type(index) is int and 0<=index<retry_count for index in indices) and indices==sorted(set(indices)),'Retained collapse witnesses must be sorted, unique and keyed to actual retry events')
    aggregatepath=proof/'RecoveryGeometryRejoins.json'
    if events:need(aggregatepath.is_file(),'Observed collapses lack separately persisted native retained aggregate')
    if aggregatepath.is_file():need(read(aggregatepath)['geometry_rejoins']==events,'Standalone retained native geometry aggregate differs')
    if last['phase']!=0:
        need(events and indices[-1]==retry_count-1 and {k:v for k,v in events[-1].items() if k!='retry_event_index'}==last,'Retained last-retry witness differs from native current state')
    coverage='Native geometry_rejoins retains the latest witness for every actual retry_event_index with a geometry event, including earlier recoveries. Current last-state can reset on a later retry or world transition; retained events remain authoritative.'
    need(type(last['phase']) is int and last['phase'] in (0,3),'Actual earned chapter ended with active or rejected geometry rejoin')
    if last['phase']==0:
        need(last['error']=='' and last['completed'] is False and last['retired_original_points']==[] and last['retired_start']==last['anchor_index']==-1 and last['saw_native_falling'] is False,'No-event native geometry state contains an event claim')
    observations=[]
    def vector(value):
        need(isinstance(value,dict) and all(type(value[k]) in (int,float) and math.isfinite(value[k]) for k in ['x','y','z']),'Invalid actual native geometry vector');return tuple(value[k] for k in ['x','y','z'])
    def admission(value):
        need(isinstance(value,dict) and all(isinstance(value[k],str) for k in ['reason','latest_refusal','support_component']),'Invalid native admission/refusal diagnostics')
        need(all(type(value[k]) is int and value[k]>=0 for k in ['attempts','scanned_points','candidate_count']) and type(value['pending_index']) is int and value['pending_index']>=-1,'Invalid native admission diagnostic counters')
        need(all(type(value[k]) in (int,float) and math.isfinite(value[k]) for k in ['world_seconds','scanned_arc','support_distance']) and value['world_seconds']>=-1 and value['scanned_arc']>=0,'Invalid native admission diagnostic numbers')
        need(type(value['support_walkable']) is bool and type(value['support_penetrating']) is bool,'Invalid native admission support observations');vector(value['position']);vector(value['support_impact'])
        probes=value['candidates'];need(isinstance(probes,list) and len(probes)==value['candidate_count'],'Native admission candidate census differs')
        for probe in probes:
            need(type(probe['index']) is int and probe['index']>=0 and type(probe['sector']) is int and probe['sector']>=-1,'Invalid native anchor candidate identity');vector(probe['position'])
            need(all(type(probe[k]) in (int,float) and math.isfinite(probe[k]) for k in ['source_walking_floor','expected_z']) and type(probe['height_matches']) is bool and type(probe['footprint_matches']) is bool,'Invalid native anchor candidate support observations')
        return value
    last_admission=admission(last['admission'])
    for event in events:
        retry_index=event['retry_event_index'];retry=report['events'][retry_index]
        need(event['phase']==3 and event['completed'] is True and event['error']=='','Observed geometry rejoin lacks actual completion')
        need(all(event[k] is False for k in ['old_3d_points_claimed_reached','source_grants','actor_teleports','regen_cheats','health_mutation_by_review']),'Geometry rejoin falsely claims visits or changes gameplay ownership/physics/health')
        need(all(event[k] is True for k in ['saw_native_falling','anchor_matches_original','grounded_at_landing','grounded_at_anchor_reach','native_gravity_only']),'Geometry rejoin lacks native fall or unchanged grounded anchor witness')
        start=event['retired_start'];anchor_index=event['anchor_index'];need(type(start) is int and type(anchor_index) is int and 0<=start<anchor_index and event['retired_span_end_exclusive']==anchor_index and event['resume_index']==anchor_index+1,'Retired old-span/unchanged anchor/cursor identity differs')
        points=event['retired_original_points'];need(isinstance(points,list) and len(points)==anchor_index-start,'Native retired old span does not exclude the unchanged anchor')
        for point in points:vector(point)
        startpos=vector(event['start']);takeoff=vector(event['takeoff']);landing=vector(event['landing']);anchor=vector(event['anchor']);reached=vector(event['reached'])
        admitted=admission(event['admission']);selected=[probe for probe in admitted['candidates'] if probe['index']==anchor_index]
        need(admitted['reason']=='admitted' and admitted['latest_refusal']=='' and admitted['pending_index']==start and admitted['support_walkable'] is True and admitted['support_penetrating'] is False and len(selected)==1,'Actual collapse lacks native admission/selected-anchor witness')
        selected_probe=selected[0];need(selected_probe['height_matches'] is True and selected_probe['footprint_matches'] is True and math.dist(vector(selected_probe['position']),anchor)<=0.001,'Unchanged original3D anchor lacks actual native support and ordinary mixed-footprint checks')
        need(math.dist(anchor,reached)<=2.000001,'Unchanged original anchor was not physically reached in3D')
        need(landing[2]<takeoff[2] and math.dist(takeoff,landing)>0,'Native descent has no actual downward displacement')
        times=[event[k] for k in ['started_at','took_off_at','landed_at','reached_at']];need(all(type(x) in (int,float) and math.isfinite(x) and x>=0 for x in times) and times==sorted(times) and times[-1]-times[0]<=20.000001,'Actual native descent/rejoin chronology or bound differs')
        before,landed=event['health_before'],event['health_landed'];need(type(before) is int and type(landed) is int and 0<landed<=before,'Actual native fall health observations invalid or increased')
        observations.append({'retryEventIndex':retry_index,'retryWorld':retry['world'],'retryPawn':retry['pawn'],'retryPendingPoint':retry['pending_point'],'retiredStart':start,'retiredEndExclusive':anchor_index,'retiredOldPointCount':len(points),'oldPointsClaimedVisited':False,'unchangedAnchorIndex':anchor_index,'resumeIndexAfterActualAnchorReach':event['resume_index'],'anchor':event['anchor'],'reached':event['reached'],'anchorReachDistance':math.dist(anchor,reached),'selectedOriginalAnchorNativeProbe':selected_probe,'unchangedOriginal3DAnchorNativeSupportObserved':True,'ordinaryMixedFootprintSupportObserved':True,'fixedMinus120AnchorPlaneRequired':False,'nativeFallingObserved':True,'groundedLandingObserved':True,'groundedUnchangedAnchorReached':True,'nativeReviewHealthMutation':False,'healthBefore':before,'healthLanded':landed,'observedNetHealthLoss':before-landed,'healthQualification':'Actual native before/landed health is preserved; net loss is not separately summed with overlapping journal damage stages or exclusively attributed when other damage could occur. No fixed87damage threshold is invented.','nativeWitness':event})
    geometrypath=proof/'RecoveryGeometryRejoin.json'
    if geometrypath.is_file():need(events and read(geometrypath)==events[-1],'Separate last geometry snapshot differs from latest retained native witness')
    elif events:need(False,'Observed geometry event lacks separately persisted native rejoin witness')
    return {'eventCount':len(observations),'anyCollapseObserved':bool(observations),'allObservedEventsWitnessed':True,'allRetiredOldSpansExplicitlyNotVisited':True,'allObservedUnchangedAnchorsPhysicallyReached':True,'eventRequired':False,'events':observations,'nativeAuditCoverage':coverage,'lastAdmissionDiagnostics':last_admission,'admissionAndRefusalDiagnosticsAreGeometryEvents':False,'fixedMinus120AnchorPlaneRequired':False,'physicalAnchorQualification':'Selected candidate must retain the unchanged original3D point and native height/ordinary mixed-footprint support witnesses. No fixed-120 anchor plane is imposed; native max44 step/support guards and both actual-world fixture results remain source/module bound. Refusals/scans alone earn no geometry event, retirement or cursor credit.','noEventQualification':'No actual collapse means no earned runtime collapse/recovery branch claim. Separate matching current native fixture coverage and a later actual fresh Shipping pair remain required.' if not observations else 'Each observed collapse is validated as explicit old-span retirement, ordinary native descent with real health observations, and grounded physical reach of the unchanged original anchor; old3D points receive no fake visit credit.'}
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--name',default='EarnedPriestL12Recovery03');p.add_argument('--editor-label',required=True);p.add_argument('--preflight',action='store_true');p.add_argument('--full-regression-verification',type=Path);a=p.parse_args()
    need(re.fullmatch(r'EarnedPriestL12[A-Za-z0-9]+',a.name) and re.fullmatch(r'Editor[1-9][0-9]*',a.editor_label),'Unsafe identity/editor label')
    source,initial,sequence=source_check()
    if a.preflight:
        print(json.dumps({'preflight':True,'sourceAlias':ALIAS,'sha256':PIN,'bytes':source.stat().st_size,'initial':initial,'ownedObjectCounts':dict(collections.Counter(initial['object_types'])),'quest3Objective':955,'rewardCopper':5000,'rewardXP':0,'sourceQuestSequence':sequence,'freshCampaignClaimed':False,'priest16And17ArrivalBytesEqual':True,'sourceFailedPriest17RemainsFailed':True}));return
    proof=BASE/a.name;need(proof.is_dir() and not(proof/'Acceptance.json').exists() and not(proof/'FailureSummary.json').exists(),'Missing/existing immutable proof')
    invpath=proof/'Invocation.json';endpath=proof/'ProcessExit.json';inv=read(invpath);end=read(endpath)
    need(type(end.get('observedExitCode')) is int and end['observedExitCode']==0 and end.get('timedOut') is False and end.get('originalSavesPreserved') is True and end.get('forcedStop',False) is False,'Native exit/timeout/original protection failed')
    need(utc(end['finishedUtc'])>=utc(inv['startedUtc']),'Run chronology differs')
    snapshotpath=BASE/(a.editor_label+'-SourceInputs.json');snapshot=read(snapshotpath)
    module=ROOT/'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll';modulekey=module.relative_to(ROOT).as_posix()
    need(sha(module)==snapshot['modules'][modulekey].lower()==inv['moduleSha256'].lower(),'Loaded/current module differs from declared editor snapshot')
    for rel,pin in snapshot['modules'].items():need(sha(ROOT/rel)==pin.lower(),'Consumed module changed: '+rel)
    for rel,pin in snapshot['files'].items():need(sha(ROOT/rel)==pin.lower(),'Consumed source changed: '+rel)
    need(a.full_regression_verification is not None,'Actual current full-regression verification is required')
    full=read(a.full_regression_verification)
    need(full['passed'] is True and full['complete'] is True and full['tests_passed']>=448 and full['native_exit_code']==0 and full['native_crash'] is False and full['source_snapshot_sha256']==sha(snapshotpath) and full['module_hashes']==snapshot['modules'] and full['source_files_verified']==len(snapshot['files']),'Actual current full448+ regression/source/module differs')
    full_log_rows=[row for row in full['files'] if Path(row['path']).name=='Native.log'];need(len(full_log_rows)==1,'Actual full-suite native log is not uniquely pinned')
    full_log=Path(full_log_rows[0]['path']);need(sha(full_log)==full_log_rows[0]['sha256']==full['log_sha256'],'Actual full-suite native log changed')
    full_text=full_log.read_text(encoding='utf-8-sig');fixture_results=re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{[^}]+\} Path=\{'+re.escape(COLLAPSE_FIXTURE)+r'\}',full_text)
    need(fixture_results==['Success'],'Current full suite lacks exactly one successful actual scripted collapse/rejoin fixture')
    authored_results=re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{[^}]+\} Path=\{'+re.escape(AUTHORED_TURN_FIXTURE)+r'\}',full_text)
    need(authored_results==['Success'],'Current full448+ suite lacks exactly one successful actual authored-turn30Hz collapse-rejoin fixture')
    original_profile=SOURCE_ROOT.parent.parent;source_failure=read(FAILURE);protected_profile=c.census(original_profile)
    second_profile=SECOND_SOURCE.parent.parent.parent;protected_second_profile=c.census(second_profile);need(protected_second_profile==read(SECOND_FAILURE)['profileBeforeAfterHashes'],'Original failed Priest17 whole profile differs')
    need(protected_profile==source_failure['profileBeforeAfterHashes'],'Original Priest16 whole profile differs from frozen failed profile')
    opts=inv['arguments']
    need('-WadReviewPaladin' not in opts,'Priest route contains Paladin flag')
    for opt in [f'/Game/Maps/L12?WadLoad={ALIAS}','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewNamedTactics','-WadReviewProgress','-WadReviewFireWand','-WadReviewL12Recovery']:
        need(opts.count(opt)==1,'Missing/duplicated actual launch flag '+opt)
    commands=[x for x in opts if x.startswith('-ExecCmds=')];need(len(commands)==1 and f'AA.ExportNativeWadPortReview campaignl12chain {proof.as_posix()}/Review.png 512' in commands[0].replace('\\','/'),'Wrong earned route/output command')
    need(not any(re.search(r'(?i)Wad(?:Items|XP|Health|Mana|Attributes|Level|Gold|Copper|Bank|ObjectData)=|WadReviewL12',x) for x in opts if x!='-WadReviewL12Recovery'),'Startup resource/route injection supplied')
    need(inv.get('loadedAlias')==ALIAS and inv.get('loadedAliasInitialSha256','').lower()==PIN,'Loaded actual source alias differs')
    originals=inv['originalSaveHashes'];need(originals and len({x['Path'].lower() for x in originals})==len(originals),'Invalid source census')
    need({p.name for p in SOURCE_ROOT.glob('*.sav')}=={Path(x['Path']).name for x in originals},'Original source census changed')
    for row in originals:need(Path(row['Path']).parent.resolve()==SOURCE_ROOT.resolve() and sha(Path(row['Path']))==row['Hash'].lower(),'Actual original save changed')
    profile=Path(inv['profile']);need(profile.resolve()==(ROOT/f'Saved/Loop13-{a.name}-ShippingRehearsal').resolve(),'Wrong isolated profile')
    earned_profile_before=c.census(profile)
    saves=profile/'Saved/SaveGames';need(sha(saves/(ALIAS+'.sav'))==PIN,'Loaded clone alias changed')
    finalpath=saves/'NativeWadCampaignTown3Review.sav';canonical=saves/'NativeWadCharacter0.sav'
    need(not any(Path(x['Path']).name==finalpath.name for x in originals),'Original source already had target Town3')
    need(finalpath.read_bytes()==canonical.read_bytes(),'Canonical differs from final Town3 alias')
    final=c.final_owner(m,finalpath.read_bytes())
    need(final['map']=='/Game/Maps/WadTown' and final['class']==4 and final['slot']==0 and final['name']==initial['name'] and final['health']>0 and final['active_quest']==-1 and final['result_quest']==3 and final['succeeded'] is True and final['bank']==initial['bank'] and 955 not in final['object_types'],'Final normal Town3 identity/consumption/reward differs')
    log=ROOT/f'Saved/Logs/SinglePlayer-20261217-{a.name}.log';text=log.read_text(encoding='utf-8-sig')
    need(not re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|Could not (?:serialize|open|append) the opt-in damage journal',text,re.I),'Native failure/defeat/journal error')
    maps=re.findall(r'LogLoad: LoadMap: /Game/Maps/(L\d+|WadTown)',text);need(maps==['L12','WadTown'],'Actual earned route continued beyond normal Town3')
    markers=['Restored WAD checkpoint in /Game/Maps/L12.','Collected WAD item type 955. Count 1.','Verified Exiguus drops the authored quest item 955 on defeat.','Verified campaign quest 3 turn-in: 50 gold, 0 experience.']
    for marker in markers:need(marker in text,'Missing native boss/objective/normal-return marker '+marker)
    need([text.index(x) for x in markers]==sorted(text.index(x) for x in markers),'Boss/objective/return chronology differs')
    need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'Native semantic finish absent')
    town=next(x for x in reversed(text.splitlines()) if 'LogLoad: LoadMap: /Game/Maps/WadTown' in x);xp=re.search(r'(?:\?|&)WadXP=(\d+)',town);need(xp and final['xp']==int(xp[1]),'Zero-XP quest reward differs from live handoff')
    logicalpath=profile/'Saved/LogicalCampaignViewport.json';logical=read(logicalpath)
    need(all(logical.get(k) is True for k in ['logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored']) and logical.get('rendered_frame_proof') is False and logical.get('rhi_initializations')==0 and logical.get('ownership_checks',0)>0 and logical.get('error')=='','Logical viewport lifecycle failed')
    journalpath=profile/'Saved/ReviewDamage.jsonl';rows=[json.loads(x) for x in journalpath.read_text(encoding='utf-8-sig').splitlines()]
    need(rows and all(x.get('schema')==1 and x.get('process_id')==inv['pid'] for x in rows),'Journal process/defeat differs')
    recoverypath=proof/'L12-recovery.json';recovery=read(recoverypath);observed_recovery=recovery_check(recovery,rows,text)
    collapse_observations=geometry_check(recovery,proof)
    focuspath=proof/'L12-focus.json';focus=read(focuspath);need(focus.get('route_passed') is True and focus.get('route_error')=='','Actual L12 focus route failed')
    before=metrics(read(OLD_FOCUS));after=metrics(focus)
    inputs=[(Path(__file__),'VerifyProducer.py.gz'),(CODEC,'ConsumedTaggedSaveCodec.py.gz'),(PRODUCER,'CurrentPreflightProducer.ps1.gz'),(snapshotpath,a.editor_label+'-SourceInputs.json.gz'),(module,'ActualLoaded-AAOriginal.dll.gz'),(log,'NativeLog.log.gz'),(journalpath,'ReviewDamage.jsonl.gz'),(QUEST,'OriginalQUEST3.INI.gz'),(source,'ActualSource16-L12Arrival.sav.gz'),(FAILURE,'Source16-FailureSummary.json.gz'),(OLD_FOCUS,'Source16-L12-focus.json.gz'),(logicalpath,'ActualLogicalCampaignViewport.json.gz')]
    inputs += [(a.full_regression_verification,'FullRegression-Verification.json.gz'),(full_log,'FullRegression-Native.log.gz'),(Path(c.__file__),'OneClassArchiveCommon.py.gz'),(SCHEMA,'AcceptanceSchema.json.gz')]
    inputs += [(original_profile/rel,'ProtectedOriginalProfile-'+rel.replace('/','__')+'.gz') for rel in protected_profile]
    inputs += [(second_profile/rel,'ProtectedOriginalPriest17Profile-'+rel.replace('/','__')+'.gz') for rel in protected_second_profile]
    inputs += [(SECOND_FAILURE,'Source17-FailureSummary.json.gz')]
    inputs += [(p,'Evidence-'+p.name+'.gz') for p in sorted(proof.glob('*.json'))]
    inputs += [(p,'Profile-'+p.relative_to(profile).as_posix().replace('/','__')+'.gz') for p in sorted(profile.rglob('*')) if p.is_file()]
    inputs += [(Path(row['Path']),'ProtectedOriginal-'+Path(row['Path']).name+'.gz') for row in originals]
    inputs += [(ROOT/rel,'Source-'+rel.replace('/','__')+'.gz') for rel in snapshot['files']]
    inputs += [(ROOT/rel,'Module-'+rel.replace('/','__')+'.gz') for rel in snapshot['modules'] if rel!=modulekey]
    need(len({name for _,name in inputs})==len(inputs) and all(not(proof/name).exists() for _,name in inputs),'Exclusive archive collision/output exists')
    files=[]
    for path,name in inputs:
        raw=path.read_bytes();packed=gzip.compress(raw,mtime=0)
        with (proof/name).open('xb') as f:f.write(packed)
        need(gzip.decompress((proof/name).read_bytes())==raw,'Archive readback differs')
        files.append({'source':str(path),'archive':name,'sha256':hashlib.sha256(raw).hexdigest(),'archiveSha256':hashlib.sha256(packed).hexdigest(),'bytes':len(raw)})
    archived={Path(x['source']).resolve():x['sha256'] for x in files}
    for rel,pin in snapshot['files'].items():need(archived[(ROOT/rel).resolve()]==pin.lower(),'Archived consumed source differs: '+rel)
    for rel,pin in snapshot['modules'].items():need(archived[(ROOT/rel).resolve()]==pin.lower(),'Archived consumed module differs: '+rel)
    for row in originals:need(sha(Path(row['Path']))==row['Hash'].lower() and archived[Path(row['Path']).resolve()]==row['Hash'].lower(),'Original save changed during archive')
    result={'schema':1,'passed':True,'complete':True,'scope':'Cold earned Priest16 actual before-boss L12 arrival through actual Exiguus defeat, Orb955 collection and normal Town3 return only. Transient retry history from the original failed fresh process is not restored. Earlier Q3 maps are carried saved history; this chapter does not certify fresh, full-campaign, pair, rendered, installer or publication acceptance.','freshCampaignClaimed':False,'rendered':False,'sourceFailedPriest16RemainsFailed':True,'sourceAlias':ALIAS,'sourceAliasSha256':PIN,'declaredEditorSnapshotLabel':a.editor_label,'sourceSnapshotSha256':sha(snapshotpath),'recordedLoadedModuleSha256':sha(module),'initial':initial,'final':final,'originalSavesPreserved':True,'originalSaveCount':len(originals),'actualMapLoads':maps,'sourceQuest3Sequence':sequence,'objectiveType':955,'objectiveConsumed':True,'rewardCopper':5000,'sourceRewardGold':50,'sourceRewardXP':0,'canonicalEqualsFinalAlias':True,'noDefeatsObserved':not any(x.get('event')=='defeat_entry' for x in rows),'nativeExitCode':0,'logicalReport':logical,'contactComparison':{'beforeFailedFresh16':before,'afterEarnedReplay':after,'contactSecondsDelta':after['boss_contact_seconds']-before['boss_contact_seconds'],'contactFractionDelta':after['bossContactFraction']-before['bossContactFraction'],'thresholdInvented':False,'qualification':focus['scope']},'journalRows':len(rows),'journalEventCounts':dict(collections.Counter(x['event'] for x in rows)),'journalDamageStagesNotSummed':True,'journalOwnerAttribution':'unknown','nativeMarkers':markers,'preflightProducerInvocationHashRecorded':False,'producerQualification':'Current execution helper archived; generic Invocation does not bind its producer hash. Actual launch arguments, source/module snapshot, original saves and process evidence independently checked.','files':files}
    need(protected_profile==c.census(original_profile),'Original failed Priest16 profile changed during archive')
    need(earned_profile_before==c.census(profile),'Earned chapter profile changed during archive')
    need(protected_second_profile==c.census(second_profile),'Original failed Priest17 profile changed during archive')
    result['acceptanceSchemaSha256']=sha(SCHEMA)
    result.update({'collapseGeometryObservations':collapse_observations,'actualRecoveryExercised':observed_recovery['anyCompletedRecoveryObserved'],'actualCollapseRejoinExercised':collapse_observations['anyCollapseObserved'],'collapseEventRequired':False,'recoveryFixClaimed':False,'fullFreshShippingPairStillRequired':True,'nativeGeometryWitnessReportKey':'last_recovery_geometry_rejoin'})
    result.update({'verifierVersion':3,'sourceFailedPriest17RemainsFailed':True,'priest16And17ArrivalBytesEqual':True,'equivalentPriest17SourceAliasSha256':PIN,'equivalentPriest17SourceProfilePreserved':True})
    result['separateAuthoredTurnFixtureCoverage']={'test':AUTHORED_TURN_FIXTURE,'actualResult':'Success','nativeLogSha256':sha(full_log),'fullRegressionVerificationSha256':sha(a.full_regression_verification),'qualification':'Exact same current full448+ native log independently records the authored-goal30Hz/controller60Hz-world positive/negative fixture. It is not substituted for an actual earned collapse event or final fresh Shipping pair.'}
    result['separateCollapseFixtureCoverage']={'test':COLLAPSE_FIXTURE,'actualResult':'Success','nativeLogSha256':sha(full_log),'fullRegressionVerificationSha256':sha(a.full_regression_verification),'qualification':'Exact current full-suite native test result covers the separate actual-world production Plan fixture. It is not claimed as an event in the earned chapter or as fresh Shipping pair acceptance.'}
    result.update({'chapterOnly':True,'coldEarnedArrival':True,'originalRetryMemoryRestored':False,'fullCampaignAcceptanceClaimed':False,'sourceFailedPriest16RemainsFailed':True,'originalProfilesPreserved':True,'sourceFileCount':len(snapshot['files']),'moduleCount':len(snapshot['modules']),'fullRegressionTests':full['tests_passed'],'fullRegressionVerificationSha256':sha(a.full_regression_verification),'normalRetryDiagnosticEnabled':True,'retryReportSha256':sha(recoverypath),'actualRecoveryObservations':observed_recovery,'recoveryEventsRequired':False,'transientTrailQualification':'The guarded L12 diagnostic enables existing ordinary same-world retry and records breadcrumbs while this new cold chapter physically walks. Original fresh-process retry memory is not restored. Any death/revival/Push/recovery is reported only when actually observed.','rewardValidationQualification':'Actual native normal Town turn-in validates Gold delta50, XP delta0 and Orb955 removal before saving and emitting the required marker. Final XP independently matches the live Town handoff URL; the final wallet is not assumed to equal the initial wallet plus reward when normal death/drop events may occur.'})
    with (proof/'Acceptance.json').open('x',encoding='utf-8') as f:json.dump(result,f,indent=2);f.write('\n')
    print(json.dumps({'acceptance':str(proof/'Acceptance.json'),'archives':len(files),'finalHealth':final['health'],'contactComparison':result['contactComparison'],'freshCampaignClaimed':False}))
if __name__=='__main__':main()
