#!/usr/bin/env python3
"""Read-only earned Priest15 cold serialized L12 recovery-body verifier; never launches UE.
--preflight only reads original source-checkpoint/failure facts. Final acceptance additionally
requires an actual current-module body-only native probe and matching full native regression.
"""
import argparse,collections,datetime,gzip,hashlib,importlib.util,json,math,re,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'ReviewArtifacts/SinglePlayer-20261217'
ALIAS='NativeWadCampaignRecoveryReview';FINAL_ALIAS='NativeWadL12RecoveryBodyReview'
STAGING=ROOT/'Saved/AgentWork/RecoveryBodyInput01';STAGING_MANIFEST=STAGING/'StagingManifest.json';STAGING_PRODUCER=ROOT/'Saved/AgentWork/stage_priest15_l12_body_input01.py'
PIN='e3bbc05fe934f88fc9fbfaafe424a90f184ce4443203d573a143a3bafa203821'
SOURCE_PROFILE=ROOT/'Saved/Loop13-Shipping-Priest-20261217-15ShippingRehearsalProfile';SOURCE_SAVES=SOURCE_PROFILE/'Saved/SaveGames'
FAILURE=ROOT/'ReviewArtifacts/Loop13-Shipping-Priest-20261217-15/FailureSummary.json'
CODEC=ROOT/'Saved/AgentWork/verify_earned_paladin_destruction03.py';PREFLIGHT=ROOT/'Saved/AgentWork/run_earned_remainder_preflight.ps1'
RULES=ROOT/'Plugins/AmuletsAndArmorPort/Source/AAOriginal/Public/NativeWadRules.h'
spec=importlib.util.spec_from_file_location('l12_body_codec',CODEC);m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
def need(v,msg):
 if not v:raise ValueError(msg)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text(encoding='utf-8-sig'))
def utc(s):
 v=datetime.datetime.fromisoformat(s.replace('Z','+00:00'));need(v.tzinfo is not None,'Missing timezone');return v
def number(v):return type(v) in (int,float) and math.isfinite(v)
def vector(v):
 need(isinstance(v,dict) and all(number(v.get(k)) for k in ['x','y','z']),'Invalid native position');return tuple(v[k] for k in ['x','y','z'])
def distance(a,b):return math.dist(vector(a),vector(b))
def field_int(save,fields,name,default=0):
 if name not in fields:return default
 typ,size,flags,at=fields[name]
 if typ=='BoolProperty':return bool(flags&0x10)
 need((typ,size) in [('IntProperty',4),('UInt16Property',2)],'Unsupported saved integer '+name)
 return struct.unpack_from('<i' if size==4 else '<H',save.raw,at)[0]
def decoded(path):
 save=m.TaggedSave(path.read_bytes());state=save.state();typ,n,flags,at=save.find('Level');need(typ=='StructProperty','Invalid saved current level');level,_=save.fields(at,at+n,True)
 typ,n,flags,at=level['Encounters'];need(typ=='MapProperty','Invalid saved encounter map');end=at+n;removed,count=struct.unpack_from('<ii',save.raw,at);at+=8;need(removed==0,'Unexpected removed encounters');boss=None
 for _ in range(count):
  name,at=save.fs(at,end);fields,at=save.fields(at,end)
  if name=='WAD Creature Exiguus':boss=field_int(save,fields,'Health')
 need(at==end and boss is not None,'Missing exact saved Exiguus')
 dropkeys=[]
 if 'DroppedItems' in level:
  typ,n,flags,at=level['DroppedItems'];need(typ=='ArrayProperty','Invalid saved drop array');end=at+n;count=struct.unpack_from('<i',save.raw,at)[0];at+=4
  for _ in range(count):
   fields,at=save.fields(at,end);dropkeys.append((field_int(save,fields,'Type'),field_int(save,fields,'AmmoIndex',-1),field_int(save,fields,'AmmoQuantity'),field_int(save,fields,'bAccessoryDataRecorded',False),field_int(save,fields,'AccessoryData')))
  need(at==end,'Trailing saved drop bytes')
 options=dict(x.split('=',1) for x in save.string('PlayerOptions').split('?') if '=' in x)
 objects=collections.Counter((x['type'],x['recorded'],x['accessory']) for x in save.objects())
 return {'state':state,'bossHealth':boss,'dropKeys':dropkeys,'drops':collections.Counter(dropkeys),'objects':objects,'casts':int(options.get('WadCasts','0')),'maxMana':int(options['WadMaxMana']),'maxHealth':int(options['WadMaxHealth'])}
def source_check():
 path=SOURCE_SAVES/(ALIAS+'.sav');need(sha(path)==PIN,'Actual Priest15 serialized post-revival source bytes differ');value=decoded(path);s=value['state']
 need(s['map']=='/Game/Maps/L12' and s['class']==4 and s['slot']==0 and s['name']=='Loop9 Priest?' and s['health']>0 and s['active_quest']==3 and s['result_quest']==2 and s['succeeded'] is True and s['object_types'].count(955)==1,'Actual source owner/Orb955/quest differs')
 need(value['bossHealth']==0 and len(value['dropKeys'])==32,'Actual serialized dead Exiguus/drop lineage differs')
 failure=read(FAILURE);need(failure['passed'] is False and failure['complete'] is False and failure['map']=='L12' and failure['routePoint']==103 and failure['observedDefeatCount']==1 and failure['observerRevived'] is True and failure['retryControllerRevived'] is False,'Original Priest15 failed-recovery qualification differs')
 actual_profile={p.relative_to(ROOT).as_posix():sha(p) for p in sorted(SOURCE_PROFILE.rglob('*')) if p.is_file()}
 need(actual_profile==failure['profileBeforeAfterHashes'],'Original entire Priest15 profile differs from frozen actual failure profile')
 return path,value
def staging_check():
 manifest=read(STAGING_MANIFEST)
 need(manifest['schema']==1 and manifest['sourceAlias']==ALIAS and manifest['sourceAliasSha256']==PIN and manifest['stagedAlias']==FINAL_ALIAS and manifest['stagedAliasSha256']==PIN and manifest['stagedAliasBytesEqualOriginal'] is True and manifest['originalProfilesPreserved'] is True,'Staged exact-source alias manifest differs')
 need(Path(manifest['sourceProfile']).resolve()==SOURCE_PROFILE.resolve() and Path(manifest['sourceSaves']).resolve()==SOURCE_SAVES.resolve() and Path(manifest['stagedSaves']).resolve()==STAGING.resolve(),'Staged source/profile paths differ')
 need({p.name for p in SOURCE_SAVES.iterdir() if p.is_file()}=={row['relative'] for row in manifest['files']},'Staging omitted/added original SaveGames files')
 need({p.name for p in STAGING.iterdir() if p.is_file()}=={row['relative'] for row in manifest['files']}|{FINAL_ALIAS+'.sav','StagingManifest.json'},'Immutable staging file set differs')
 for row in manifest['files']:
  source=Path(row['original']);staged=Path(row['staged'])
  need(source.parent.resolve()==SOURCE_SAVES.resolve() and staged.parent.resolve()==STAGING.resolve() and source.name==staged.name==row['relative'] and sha(source)==row['sha256']==sha(staged),'Exact original/staged SaveGames bytes differ')
 need(sha(STAGING/(FINAL_ALIAS+'.sav'))==PIN==sha(STAGING/(ALIAS+'.sav')),'Renamed staged bytes differ from exact original alias')
 actual_profile={p.relative_to(ROOT).as_posix():sha(p) for p in sorted(SOURCE_PROFILE.rglob('*')) if p.is_file()}
 need(actual_profile==manifest['originalProfileHashes'],'Real Priest15 profile changed from staging-time byte census')
 return manifest
def regression_check(path,snapshotpath,snapshot):
 v=read(path)
 need(v.get('passed') is True and v.get('complete') is True and v.get('native_exit_code')==0 and v.get('native_crash') is False,'Actual full regression failed')
 need(type(v.get('tests_passed')) is int and v['tests_passed']>=444,'Full current-module regression count below444')
 need(v['source_snapshot_sha256']==sha(snapshotpath) and v['module_hashes']==snapshot['modules'] and v['source_files_verified']==len(snapshot['files']),'Full regression is not the actual consumed body-probe snapshot/module')
 return v
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--name',default='EarnedPriestL12Body01');p.add_argument('--editor-label',required=True);p.add_argument('--regression-verification',type=Path);p.add_argument('--preflight',action='store_true');a=p.parse_args()
 need(re.fullmatch(r'EarnedPriestL12Body[A-Za-z0-9]+',a.name) and re.fullmatch(r'Editor[1-9][0-9]*',a.editor_label),'Unsafe body evidence/editor label')
 source,initial=source_check();staged_manifest=staging_check()
 if a.preflight:
  print(json.dumps({'preflight':True,'sourceAlias':ALIAS,'sourceAliasSha256':PIN,'stagedAlias':FINAL_ALIAS,'stagedAliasBytesEqualOriginal':True,'stagedOriginalSaveFiles':staged_manifest['originalSaveFileCount'],'initial':initial['state'],'initialSavedExiguusHealth':initial['bossHealth'],'initialSavedDropCount':len(initial['dropKeys']),'sourceSuccessfulCasts':initial['casts'],'bodyOnly':True,'coldSerializedState':True,'originalRetryMemoryRestored':False,'fullQuestAcceptanceClaimed':False,'freshCampaignClaimed':False,'sourceFailedPriest15RemainsFailed':True}));return
 need(a.regression_verification is not None,'Exact actual full-regression Verification.json is required')
 proof=BASE/a.name;need(proof.is_dir() and not(proof/'Acceptance.json').exists() and not(proof/'FailureSummary.json').exists(),'Missing/already concluded immutable proof')
 invpath=proof/'Invocation.json';exitpath=proof/'ProcessExit.json';inv=read(invpath);end=read(exitpath)
 need(type(end.get('observedExitCode')) is int and end['observedExitCode']==0 and end.get('timedOut') is False and end.get('forcedStop',False) is False and end.get('originalSavesPreserved') is True,'Actual native exit/timeout/protection failed')
 need(utc(end['finishedUtc'])>=utc(inv['startedUtc']),'Invalid native process chronology')
 snapshotpath=BASE/(a.editor_label+'-SourceInputs.json');snapshot=read(snapshotpath);modulekey='Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'
 need(snapshot['files'] and snapshot['modules'] and inv['moduleSha256'].lower()==snapshot['modules'][modulekey].lower(),'Actual loaded/declared module differs')
 for group in ['files','modules']:
  for rel,pin in snapshot[group].items():need(sha(ROOT/rel)==pin.lower(),'Consumed source/module changed: '+rel)
 regression=regression_check(a.regression_verification,snapshotpath,snapshot)
 opts=inv['arguments']
 for flag in [f'/Game/Maps/L12?WadLoad={FINAL_ALIAS}','-nullrhi','-WadReviewNamedTactics','-WadReviewL12RecoveryBody','-WadReviewProgress','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport']:
  need(opts.count(flag)==1,'Missing/duplicated body-only launch flag '+flag)
 commands=[x for x in opts if x.startswith('-ExecCmds=')];need(len(commands)==1 and f'AA.ExportNativeWadPortReview l12recoverybody {proof.as_posix()}/Review.png 512' in commands[0].replace('\\','/'),'Wrong actual body-only diagnostic mode/output')
 need(not any(re.search(r'(?i)Wad(?:Items|XP|Health|Mana|Attributes|Level|Gold|Copper|Bank|ObjectData)=|WadReviewPaladin|WadReviewL12(?!RecoveryBody)',x) for x in opts),'Startup state/resource/class/route injection supplied')
 need(inv['loadedAlias']==FINAL_ALIAS and inv['loadedAliasInitialSha256'].lower()==PIN,'Actual loaded renamed checkpoint differs')
 originals=inv['originalSaveHashes'];need(originals and len({x['Path'].lower() for x in originals})==len(originals),'Invalid original-save census')
 need({p.name for p in STAGING.glob('*.sav')}=={Path(x['Path']).name for x in originals},'Protected staged-original save file set differs')
 for row in originals:need(Path(row['Path']).parent.resolve()==STAGING.resolve() and sha(Path(row['Path']))==row['Hash'].lower(),'Protected staged-original save changed')
 original_before={p.relative_to(SOURCE_PROFILE).as_posix():sha(p) for p in sorted(SOURCE_PROFILE.rglob('*')) if p.is_file()}
 profile=Path(inv['profile']);need(profile.resolve()==(ROOT/f'Saved/Loop13-{a.name}-ShippingRehearsal').resolve(),'Wrong isolated body profile');saves=profile/'Saved/SaveGames';need(sha(saves/(ALIAS+'.sav'))==PIN,'Loaded exact source alias bytes changed')
 finalpath=saves/(FINAL_ALIAS+'.sav');canonical=saves/'NativeWadCharacter0.sav';need(finalpath.read_bytes()==canonical.read_bytes(),'Actual final body checkpoint differs from live canonical save');final=decoded(finalpath)
 s=final['state'];before=initial['state'];need(s['map']=='/Game/Maps/L12' and s['class']==4 and s['slot']==0 and s['name']==before['name'] and s['health']>0 and s['active_quest']==before['active_quest'] and s['result_quest']==before['result_quest'] and s['succeeded']==before['succeeded'] and s['xp']==before['xp'] and s['wallet']==before['wallet'] and s['bank']==before['bank'] and s['object_types'].count(955)==1 and final['bossHealth']==0,'Body-only final owner/orb/dead-boss/quest/economy differs')
 need(initial['drops']==final['drops'] and initial['objects']==final['objects'],'This first-corridor body probe changed owned/drop payloads; any pickup extension requires explicit native E provenance and a reviewed verifier')
 reportpath=proof/'RecoveryBody.json';report=read(reportpath)
 body=validate_report(report,initial,final)
 log=ROOT/f'Saved/Logs/SinglePlayer-20261217-{a.name}.log';text=log.read_text(encoding='utf-8-sig')
 need(not re.search(r'review failed|Fatal error|Unhandled Exception|Assertion failed|defeated the player|player was defeated|Campaign defeat at|Defeat recorded',text,re.I),'Actual native body failure/defeat observed')
 need(re.findall(r'LogLoad: LoadMap: /Game/Maps/(L\d+|WadTown)',text)==['L12'],'Body probe crossed/reloaded unexpected map')
 need(re.search(r'LogTemp: Display: Native WAD port review finished\s*$',text,re.M),'Actual native semantic finish absent')
 costs=re.findall(r'\{TEXT\("43"\),\s*TEXT\("Push"\),\s*ESpellSchool::Cleric,\s*ESpellEffect::Projectile,\s*(\d+),',RULES.read_text(encoding='utf-8-sig'));need(len(costs)==1,'Actual consumed Cleric Push source cost differs');cost=int(costs[0]);need(cost>0 and re.search(r'Cast Push for '+str(cost)+r' mana\.',text),'No ordinary native Push cast/source-mana-spend log')
 need(body['sourceCost']==cost,'Native body report source Push mana cost differs from actual consumed rules')
 logicalpath=profile/'Saved/LogicalCampaignViewport.json';logical=read(logicalpath);need(all(logical.get(k) is True for k in ['logical_viewport','original_viewport_restored','no_draw_path','rendering_flag_restored']) and logical.get('rendered_frame_proof') is False and logical.get('rhi_initializations')==0 and logical.get('error')=='','Actual logical viewport lifecycle failed')
 journalpath=profile/'Saved/ReviewDamage.jsonl';rows=[json.loads(x) for x in journalpath.read_text(encoding='utf-8-sig').splitlines() if x] if journalpath.is_file() else []
 need(all(x.get('schema')==1 and x.get('process_id')==inv['pid'] for x in rows) and not any(x['event']=='defeat_entry' or x.get('defeated') is True for x in rows),'Actual body journal process/defeat differs')
 inputs=[(Path(__file__),'VerifyProducer.py.gz'),(ROOT/'Saved/AgentWork/earned_priest_l12_body_acceptance.schema.json','AcceptanceSchema.json.gz'),(STAGING_MANIFEST,'StagingManifest.json.gz'),(STAGING_PRODUCER,'StagingProducer.py.gz'),(CODEC,'TaggedSaveCodecProducer.py.gz'),(PREFLIGHT,'CurrentPreflightProducer.ps1.gz'),(ROOT/'scripts/native_review_network_arguments.ps1','NetworkArgumentsProducer.ps1.gz'),(snapshotpath,a.editor_label+'-SourceInputs.json.gz'),(a.regression_verification,'ActualFullRegression-Verification.json.gz'),(log,'NativeLog.log.gz'),(source,'ActualSource15-RecoveryReview.sav.gz'),(FAILURE,'Source15-FailureSummary.json.gz'),(ROOT/'Content/Maps/L12.umap','ActualL12.umap.gz'),(ROOT/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/L12.MAP','OriginalL12.MAP.gz')]
 inputs += [(p,'Evidence-'+p.name+'.gz') for p in sorted(proof.glob('*.json'))]
 inputs += [(p,'Profile-'+p.relative_to(profile).as_posix().replace('/','__')+'.gz') for p in sorted(profile.rglob('*')) if p.is_file()]
 inputs += [(Path(row['Path']),'ProtectedOriginal-'+Path(row['Path']).name+'.gz') for row in originals]
 inputs += [(p,'RealSourceProfile-'+p.relative_to(SOURCE_PROFILE).as_posix().replace('/','__')+'.gz') for p in sorted(SOURCE_PROFILE.rglob('*')) if p.is_file()]
 inputs += [(ROOT/rel,'Source-'+rel.replace('/','__')+'.gz') for rel in snapshot['files']]
 inputs += [(ROOT/rel,'Module-'+rel.replace('/','__')+'.gz') for rel in snapshot['modules']]
 need(len({name for _,name in inputs})==len(inputs) and all(not(proof/name).exists() for _,name in inputs),'Exclusive archive collision/output exists');files=[]
 for path,name in inputs:
  raw=path.read_bytes();packed=gzip.compress(raw,mtime=0)
  with (proof/name).open('xb') as f:f.write(packed)
  need(gzip.decompress((proof/name).read_bytes())==raw,'Exact archive readback differs');files.append({'source':str(path),'archive':name,'bytes':len(raw),'sha256':hashlib.sha256(raw).hexdigest(),'archiveSha256':hashlib.sha256(packed).hexdigest()})
 archived={Path(x['source']).resolve():x['sha256'] for x in files}
 for group in ['files','modules']:
  for rel,pin in snapshot[group].items():need(archived[(ROOT/rel).resolve()]==pin.lower(),'Archived consumed source/module differs')
 need(original_before=={p.relative_to(SOURCE_PROFILE).as_posix():sha(p) for p in sorted(SOURCE_PROFILE.rglob('*')) if p.is_file()},'Original actual Priest15 profile changed during verification/archive')
 staging_check()
 result={'schema':1,'passed':True,'complete':True,'scope':'BODYONLY cold serialized L12 recovery body/corridor probe; no original retry memory, full quest or fresh campaign acceptance','earnedEvidenceName':a.name,'bodyOnly':True,'coldSerializedState':True,'originalRetryMemoryRestored':False,'fullQuestAcceptanceClaimed':False,'freshCampaignClaimed':False,'sourceFailedPriest15RemainsFailed':True,'sourceAlias':ALIAS,'sourceAliasSha256':PIN,'declaredEditorSnapshotLabel':a.editor_label,'sourceSnapshotSha256':sha(snapshotpath),'recordedLoadedModuleSha256':sha(ROOT/modulekey),'fullRegressionTests':regression['tests_passed'],'fullRegressionVerificationSha256':sha(a.regression_verification),'sourceFileCount':len(snapshot['files']),'moduleCount':len(snapshot['modules']),'originalSavesPreserved':True,'originalProfilesPreserved':True,'originalSaveCount':len(originals),'nativeExitCode':0,'initial':before,'final':s,'initialSavedExiguusHealth':0,'initialSavedDropCount':len(initial['dropKeys']),'finalSavedDropCount':len(final['dropKeys']),'actualSwept1025BlockerObserved':True,'pushCastObserved':True,'pushManaSpendObserved':True,'blockerDisplacementObserved':True,'firstLocalCorridorCleared':True,'normalMovementObserved':True,'dropsOwnershipPreserved':True,'noSourceGrantsObserved':True,'noActorTeleportsObserved':True,'noRegenCheatsObserved':True,'bodyProof':body,'manaQualification':'Native ordinary Cast Push log and actual successful-cast increase bind real source mana spending. Later mana observations may include active natural regeneration; their net difference is not equated with exact cast cost.','logicalReport':logical,'journalAvailable':journalpath.is_file(),'journalRows':len(rows),'journalStagesNotSummed':True,'journalOwnerAttribution':'unknown','preflightProducerInvocationHashRecorded':False,'producerQualification':'Generic launch helper archived; Invocation does not itself bind its producer hash. Actual argument/source/module/save/process evidence is independently checked.','files':files}
 result['stagedAlias']=FINAL_ALIAS;result['stagedAliasSha256']=PIN;result['stagedAliasBytesEqualOriginal']=True;result['stagingManifestSha256']=sha(STAGING_MANIFEST)
 result['originalSourceSaveCount']=staged_manifest['originalSaveFileCount'];result['originalSaveCount']=staged_manifest['originalSaveFileCount'];result['protectedStagedSaveCount']=len(originals)
 result['invocationOriginalSaveHashesReferToStaging']=True;result['originalProfileBoundToFrozenFailure']=True
 result['nativeBodyReportSha256']=sha(reportpath);result['finalProbeAliasSha256']=sha(finalpath)
 with (proof/'Acceptance.json').open('x',encoding='utf-8') as f:json.dump(result,f,indent=2);f.write('\n')
 print(json.dumps({'acceptance':str(proof/'Acceptance.json'),'archives':len(files),'fullRegressionTests':regression['tests_passed'],'bodyOnly':True,'freshCampaignClaimed':False}))
def validate_report(report,initial,final):
 need(report.get('schema')==1 and isinstance(report.get('scope'),str) and report['scope'].startswith('BODYONLY:') and report.get('passed') is True and report.get('complete') is True and report.get('error')=='','Native BODYONLY result failed')
 need(report.get('source_slot')==FINAL_ALIAS and report.get('map')==12 and report.get('character_class')==4 and report.get('character_slot')==0 and report.get('character_name')=='Loop9 Priest?','Native actual staged source/owner differs')
 for flag in ['retry_memory_restored','quest_advanced','source_grants','actor_teleports','regen_cheats']:need(report.get(flag) is False,'Native forbidden memory/quest/grant/teleport/regen-cheat claim '+flag)
 for flag in ['pushCastObserved','pushManaSpendObserved','blockerDisplacementObserved','corridor_before_blocked','corridor_after_clear','firstLocalCorridorCleared','final_current_corridor_clear','normalMovementObserved','dropsOwnershipPreserved','checkpoint_saved']:need(report.get(flag) is True,'Native actual body proof missing '+flag)
 need(report.get('blocker_tag')=='WAD Creature Thing 499' and report.get('blocker_source_type')==1025 and report.get('blocker_initial_health',0)>0 and report.get('blocker_final_health')==report['blocker_initial_health'],'Native actually swept live source1025 body/unchanged health differs')
 need(report.get('initial_drops')==report.get('final_drops')==32 and report.get('initial_xp')==report.get('final_xp')==initial['state']['xp']==final['state']['xp'],'Native source drops/XP changed')
 need(report.get('initial_successful_casts')==initial['casts'] and report.get('final_successful_casts')==final['casts'] and final['casts']>initial['casts'],'Actual native successful-cast progression differs')
 need(number(report.get('initial_health')) and 0<report['initial_health']<=initial['maxHealth'] and number(report.get('initial_mana')) and 0<=report['initial_mana']<=initial['maxMana'],'Invalid native initial actual resource observation')
 need(report.get('final_health')==final['state']['health'] and report.get('final_mana')==final['state']['mana'],'Native final resource observations differ from actual saved owner')
 origin=vector(report['initial_position']);goal=vector(report['local_goal']);finish=vector(report['final_position']);need(math.dist(origin,(3403.0283270965956,2540.642281201219,29.149999415920774))<0.1,'Probe did not begin within native actual-saved revival-anchor tolerance')
 expected=(origin[0]+.892246706*32,origin[1]+.451548243*32,origin[2]);need(math.dist(goal,expected)<0.001,'Probe local goal differs from recorded input direction/32-unit corridor')
 walked=math.dist(origin[:2],finish[:2]);need(number(report.get('normal_movement_distance')) and report['normal_movement_distance']>=24 and walked>=24 and abs(walked-report['normal_movement_distance'])<0.01,'Actual native normal XY movement did not reach its declared body-only24-unit stop bound')
 need(sum((finish[i]-origin[i])*(goal[i]-origin[i]) for i in range(2))>0,'Observed native player motion did not follow first local corridor')
 need(number(report.get('clearance_observed_world_seconds')) and report['clearance_observed_world_seconds']>=0,'Missing actual full32-unit corridor clearance observation time')
 need(report.get('push_source_mana_cost',0)>0 and report.get('healing_reserve')==1050,'Native source Push cost/healing reserve differs');cost=report['push_source_mana_cost'];attempts=report.get('push_attempts')
 need(isinstance(attempts,list) and 1<=len(attempts)<=12,'Native bounded Push attempt records missing/invalid');successful=[];spend=[];moves=[];joint=[]
 for row in attempts:
  for key in ['mana_before','mana_immediate','mana_observed','casts_before','casts_immediate','casts_observed']:need(number(row.get(key)) and row[key]>=0,'Invalid actual Push resource/cast sample '+key)
  need(row['mana_before']>1050+cost and row['casts_before']<=row['casts_immediate']<=row['casts_observed'] and row['casts_observed']-row['casts_before'] in (0,1),'Ordinary Push affordability/reserve or per-attempt cast counters differ')
  moved=distance(row['blocker_before'],row['blocker_observed']);need(type(row.get('native_cast_confirmed')) is bool,'Missing native cast confirmation boolean')
  if row['native_cast_confirmed']:
   need(row['casts_observed']==row['casts_before']+1,'Claimed native cast lacks actual successful-cast increment');successful.append(row)
   if min(row['mana_immediate'],row['mana_observed'])<row['mana_before']:spend.append(row)
   if moved>=1:moves.append(moved)
   if min(row['mana_immediate'],row['mana_observed'])<row['mana_before'] and moved>=1:joint.append(row)
 need(successful and spend and moves and joint,'Actual confirmed Push cast/spend/physical displacement not jointly observed in one attempt')
 vector(report['blocker_initial_position']);vector(report['blocker_final_position'])
 return {'sourceCost':cost,'healingReserve':1050,'pushAttempts':len(attempts),'successfulPushObservations':len(successful),'manaSpendObservations':len(spend),'successfulObservedDisplacements':moves,'blockerTag':report['blocker_tag'],'blockerSourceType':1025,'blockerHealthBefore':report['blocker_initial_health'],'blockerHealthAfter':report['blocker_final_health'],'initialPosition':report['initial_position'],'localGoal':report['local_goal'],'finalPosition':report['final_position'],'normalMovementDistance':walked,'clearanceObservedWorldSeconds':report['clearance_observed_world_seconds'],'manaObservationsMayIncludeNaturalRegen':True,'nativeReportScope':report['scope']}
if __name__=='__main__':main()
