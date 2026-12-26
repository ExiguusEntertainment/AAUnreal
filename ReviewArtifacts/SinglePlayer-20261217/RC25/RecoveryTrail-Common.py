"""Shared read-only checks for individual fresh Shipping/reload archive templates.
No native launch, pair acceptance, source edits, or creation-time Town0 assumptions.
"""
import collections,gzip,hashlib,importlib.util,io,json,struct,sys,tarfile
from pathlib import Path
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[2]
FRESH_HELPER=ROOT/'ReviewArtifacts/SinglePlayer-20261217/VerifyFreshShippingCampaigns.py'
RELOAD_HELPER=ROOT/'Saved/AgentWork/verify_final_shipping_reloads.py'
CODEC=ROOT/'Saved/AgentWork/verify_earned_paladin_destruction03.py'
QUESTDIR=ROOT/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC'
def need(v,m):
 if not v:raise ValueError(m)
def digest(raw):return hashlib.sha256(raw).hexdigest()
def sha(path):
 h=hashlib.sha256()
 with Path(path).open('rb') as f:
  for block in iter(lambda:f.read(1024*1024),b''):h.update(block)
 return h.hexdigest()
def read(path):return json.loads(Path(path).read_text(encoding='utf-8-sig'))
def load_helper(name,path):
 spec=importlib.util.spec_from_file_location(name,path);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);return module
def census(root):return {p.relative_to(root).as_posix():sha(p) for p in sorted(root.rglob('*')) if p.is_file()}

def final_owner(codec,raw):
 save=codec.TaggedSave(raw);options=dict(x.split('=',1) for x in save.string('PlayerOptions').split('?') if '=' in x)
 typ,n,flags,at=save.find('Quest');need(typ=='StructProperty','Wrong final Quest type');quest,_=save.fields(at,at+n,True)
 def integer(name,default):
  if name not in quest:return default
  typ,size,flags,at=quest[name];need((typ,size) in [('IntProperty',4),('Int64Property',8)],'Wrong final Quest integer type')
  return struct.unpack_from('<q' if size==8 else '<i',raw,at)[0]
 result={'map':save.string('LevelPackage'),'class':int(options['WadClass']),'slot':int(options['WadCharacterSlot']),'name':bytes.fromhex(options['WadNameHex']).decode(),'health':int(options['WadHealth']),'mana':int(options['WadMana']),'xp':int(options['WadXP']),'level':int(options['WadLevel']),'wallet':100*integer('Gold',0)+integer('CopperRemainder',0),'bank':integer('BankCopper',0),'active_quest':integer('Active',-1),'result_quest':integer('ResultQuest',-1),'succeeded':bool(quest.get('bSucceeded',('BoolProperty',0,0,0))[2]&0x10),'object_types':[x['type'] for x in save.objects()]}
 need(result['wallet']>=0 and result['bank']>=0,'Negative final saved money');return result
def package_context(evidence,candidate):
 evidence=Path(evidence).resolve(strict=True);candidate=Path(candidate).resolve(strict=True);inv=read(evidence/'Invocation.json')
 name=inv['characterClass'];need(name in ('Paladin','Priest'),'Unsupported fresh class');class_id={'Paladin':8,'Priest':4}[name]
 profile=Path(inv['profile']).resolve(strict=True);package=Path(inv['executable']).resolve(strict=True).parents[3]
 metadata=read(package/'ReleaseBuild.json');receiptpath=candidate/'PayloadVerification.json';receipt=read(receiptpath);build=read(candidate/'BuildInputs.json')
 need(receipt['passed'] is True and build['passed'] is True and metadata['sourceCommit']==receipt['releaseBuild']['sourceCommit']==inv['packageSourceCommit'],'Actual candidate/source/receipt differs')
 need(metadata['configuration']=='Shipping' and metadata['rehearsal'] is False and metadata['version']==receipt['releaseBuild']['version'],'Actual primary Shipping package identity differs')
 if 'packageRoot' in receipt:need(Path(receipt['packageRoot']).resolve()==package,'Frozen candidate receipt belongs to another package path')
 need(sha(candidate/'BuildInputs.json')==receipt['buildInputsSha256'] and sha(candidate/'BuildResult.json')==receipt['buildResultSha256'],'Frozen candidate build receipt bytes changed')
 for rel,pin in receipt['payloadHashes'].items():need(sha(package/rel)==pin.lower(),'Actual immutable package file changed: '+rel)
 need(receipt['payloadFilesChecked']==len(receipt['payloadHashes']) and len(receipt['payloadHashes'])>0,'Incomplete actual full payload receipt')
 payload={'exe':receipt['executableSha256'].lower(),'archives':{p.name:sha(p) for p in sorted((package/'UnrealAA/Content/Paks').iterdir()) if p.is_file()},'sourceCommit':metadata['sourceCommit'],'release_manifest_sha256':sha(package/'ReleaseBuild.json')}
 need(sha(Path(inv['executable']))==payload['exe']==inv['executableSha256'].lower() and payload['release_manifest_sha256']==inv['packageManifestSha256'].lower(),'Actual consumed Shipping executable/manifest differs')
 prepath=candidate/'ChosenEditorSnapshot.json';postpath=candidate/'PostBuildEditorSnapshot.json';pre=read(prepath);post=read(postpath);regpath=candidate/'PostBuildFullRegression-Verification.json';reg=read(regpath)
 need(sha(prepath)==build['sourceSnapshotSha256'] and pre['files']==post['files'] and post['head']==metadata['sourceCommit'],'Exact pre/post build source binding differs')
 need(sha(postpath)==receipt['postBuildSourceSnapshotSha256'] and post['modules']==receipt['postBuildModuleHashes'],'Frozen actual post-build module snapshot differs')
 need(reg['passed'] is True and reg['complete'] is True and reg['native_exit_code']==0 and reg['native_crash'] is False and reg['source_snapshot_sha256']==sha(postpath) and reg['module_hashes']==post['modules'] and reg['source_files_verified']==len(post['files']),'Actual post-build full regression not bound to final source/module')
 need(reg['tests_passed']==receipt['actualFullRegressionCount'] and reg['tests_passed']>=build['fullRegressionTests'] and sha(regpath)==receipt['postBuildFullRegressionSha256'],'Actual dynamic full-regression count/bytes differ')
 return {'evidence':evidence,'candidate':candidate,'invocation':inv,'class':name,'class_id':class_id,'profile':profile,'package':package,'metadata':metadata,'receiptpath':receiptpath,'receipt':receipt,'build':build,'payload':payload,'prepath':prepath,'pre':pre,'postpath':postpath,'post':post,'regressionpath':regpath,'regression':reg}
def exact_source_archive(context,override=None):
 build=context['build'];reference=Path(override).resolve(strict=True) if override else None;expected=None
 for key,pin_key in [('recoveryBodyVerification','recoveryBodyAcceptanceSha256'),('earnedL73Verification','earnedL73AcceptanceSha256'),('earnedPriestL51Verification','earnedPriestL51AcceptanceSha256'),('earnedL74Verification','earnedL74AcceptanceSha256'),('earnedL12Verification','earnedL12AcceptanceSha256')]:
  if key in build and (reference is None or Path(build[key]).resolve()==reference):reference=Path(build[key]).resolve(strict=True);expected=build[pin_key];break
 need(reference is not None and expected is not None,'No frozen same-source earned byte-archive reference; supply a reference declared in candidate BuildInputs')
 accept=read(reference);need(accept['passed'] is True and accept['complete'] is True and sha(reference)==expected and accept['sourceSnapshotSha256']==sha(context['prepath']),'Actual immutable source-archive reference differs')
 indexed={x['archive']:x for x in accept['files']};buffer=io.BytesIO()
 with tarfile.open(fileobj=buffer,mode='w:') as tar:
  for rel,pin in context['pre']['files'].items():
   name='Source-'+rel.replace('/','__')+'.gz';record=indexed[name];packed=(reference.parent/name).read_bytes();raw=gzip.decompress(packed)
   need(digest(raw)==pin.lower()==record['sha256'] and digest(packed)==record['archiveSha256'],'Exact immutable consumed source differs: '+rel)
   info=tarfile.TarInfo(rel);info.size=len(raw);tar.addfile(info,io.BytesIO(raw))
 return buffer.getvalue(),{'referenceAcceptance':str(reference),'referenceAcceptanceSha256':sha(reference),'sourceFiles':len(context['pre']['files']),'preSnapshotSha256':sha(context['prepath']),'postSnapshotSha256':sha(context['postpath']),'postEditorLabel':context['receipt']['actualFinalEditorLabel'],'postEditorModuleHashes':context['post']['modules'],'qualification':'Exact source bytes come from immutable accepted pre-build archives and match both pre/post source hash sets. Their earned runtime coverage is not substituted for this fresh run; actual Shipping gameplay code is integrated into the separately archived executable.'}
def object_counter(objects):return collections.Counter((x['type'],x['accessory'],x['recorded']) for x in objects)
def check_ledger(ledger):
 rows=ledger['rows'];need(ledger['schema']==1 and ledger['enabled'] is True and ledger['overflowed'] is False and ledger['row_count']==len(rows)>0,'Incomplete Town ledger')
 wallet=bank=0;accepted=collections.Counter();refused=collections.Counter()
 owner_fields=('objects','ready','hand','worn','jewelry','identified','identification_recorded')
 for index,row in enumerate(rows):
  before,after=row['before'],row['after'];action=row['action'];price=row['source_unit_price'];kind=row['type'];selection=row['selection']
  need(row['ordinal']==index and type(row['accepted']) is bool and action in ('purchase','sale','deposit','withdraw','inn_room'),'Invalid actual transaction identity/action')
  need(price>=0 and before['metadata_valid'] is True and after['metadata_valid'] is True and min(before['wallet'],before['bank'],after['wallet'],after['bank'])>=0,'Invalid actual owned state or money')
  need(row['item_count_before']==sum(x['type']==kind for x in before['objects']) and row['item_count_after']==sum(x['type']==kind for x in after['objects']),'Actual owned item counts differ')
  if not row['accepted']:need(before==after,'Refused normal transaction mutated state');refused[action]+=1;continue
  dw=after['wallet']-before['wallet'];db=after['bank']-before['bank'];need(before['tier']==after['tier'],'Transaction mutated stock progression')
  if action=='purchase':
   need(dw==-price and db==0 and selection==kind and after['objects'][:-1]==before['objects'] and after['objects'][-1]=={'type':kind,'accessory':0,'recorded':False},'Normal purchase money/owned append differs')
  elif action=='sale':
   cb,ca=object_counter(before['objects']),object_counter(after['objects']);removed=cb-ca
   need(price>0 and dw==price and db==0 and 0<=selection<len(before['objects']) and before['objects'][selection]['type']==kind and len(after['objects'])==len(before['objects'])-1 and not(ca-cb) and sum(removed.values())==1 and next(iter(removed))[0]==kind,'Normal sale money/owned removal differs')
  else:
   need(kind==0 and all(before[k]==after[k] for k in owner_fields),'Normal bank/Inn action mutated owned state')
   if action=='inn_room':need(row['bank_shop'] is False and 0<=selection<4 and price==[0,200,1000,2000][selection] and dw==-price and db==0,'Original Inn room fee differs')
   else:
    need(row['bank_shop'] is True and 0<=selection<4 and price==[1000,100,10,1][selection],'Original bank denomination differs')
    if action=='withdraw':need(dw==price and db==-price,'Normal bank withdrawal differs')
    else:
     count=before['wallet']//price if selection==0 else (before['wallet']//price)%10;amount=count*price;need(dw==-amount and db==amount,'Normal denomination deposit differs')
  accepted[action]+=1;wallet+=dw;bank+=db
 need(wallet==ledger['net_wallet_delta'] and bank==ledger['net_bank_delta'],'Aggregate accepted Town deltas differ')
 return {'rows':len(rows),'acceptedActions':dict(accepted),'refusedActions':dict(refused),'netWalletDelta':wallet,'netBankDelta':bank,'acceptedMoneyAndObjectChangesVerified':True,'refusedActionsUnchanged':True,'qualification':'Source pricing is independently validated by native observer/reload logic. This archive also checks recorded owner changes, exact money deltas, bank denominations and original Inn fees; non-Town money events are not invented or silently folded into Town rows.'}
def archive_frozen(proof,inputs,extras=()):
 names=[n for _,n in inputs]+[n for _,n,_ in extras];need(len(set(names))==len(names) and all(not(proof/n).exists() for n in names),'Exclusive archive name collision')
 frozen=[(str(path),name,Path(path).read_bytes()) for path,name in inputs]+[(source,name,raw) for source,name,raw in extras];files=[]
 for source,name,raw in frozen:
  packed=gzip.compress(raw,mtime=0)
  with (proof/name).open('xb') as f:f.write(packed)
  need(gzip.decompress((proof/name).read_bytes())==raw,'Exact archive byte readback differs')
  files.append({'source':source,'archive':name,'bytes':len(raw),'sha256':digest(raw),'archiveSha256':digest(packed)})
 return files
def write_result(path,value):
 need(not path.exists() and not path.with_name(path.name+'.gz').exists(),'Exclusive result already exists')
 with path.open('x',encoding='utf-8') as f:json.dump(value,f,indent=2);f.write('\n')
 raw=path.read_bytes()
 with path.with_name(path.name+'.gz').open('xb') as f:f.write(gzip.compress(raw,mtime=0))
 need(gzip.decompress(path.with_name(path.name+'.gz').read_bytes())==raw,'Exact summary byte readback differs')
 return digest(raw)
