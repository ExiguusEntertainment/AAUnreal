"""Read-only validation of earned Q3..Q6 prepared-chain evidence. Never launches UE.

Usage: python Saved/AgentWork/verify_earned_remainder.py --seed-town2 PATH
 --proof Q3DIR --proof Q4DIR --proof Q5Q6DIR --output NEW.json
Alternative last two proofs: lost-city completion is normally Q5+Q6 together;
destructionpreparedchain can be validated independently with --single.
Native completion has already checked original catalog prices/rewards; this
independent audit rechecks row arithmetic, actual alias provenance and lineage.
"""
import argparse
import hashlib
import json
import re
import uuid
from pathlib import Path

MODES = {
 'undeadpreparedchain': (2, (3,), 'UndeadPreparation-journey.json'),
 'templepreparedchain': (3, (4,), 'TemplePreparation-journey.json'),
 'lostcitypreparedchain': (4, (5, 6), 'LostCityPreparation-journey.json'),
 'destructionpreparedchain': (5, (6,), 'DestructionPreparation-journey.json'),
}
REWARDS = {3: (50, 0), 4: (35, 200000), 5: (75, 0), 6: (100, 350000)}

def require(ok, reason):
 if not ok: raise ValueError(reason)

def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()

class Audit:
 def __init__(self): self.inputs = {}
 def file(self, path):
  p = Path(path).resolve(); require(p.is_file(), f'Missing actual evidence: {p}')
  self.inputs[str(p)] = sha(p); return p
 def json(self, path): return json.loads(self.file(path).read_text(encoding='utf-8-sig'))

def ledger_check(v):
 require(v.get('schema') == 1 and v.get('enabled') is True and v.get('overflowed') is False, 'Incomplete native Town ledger')
 uuid.UUID(v['session'])
 rows = v['rows']; require(isinstance(rows, list) and len(rows) == v['row_count'] and len(rows) <= 100000, 'Ledger row census differs')
 wallet = bank = 0
 for i, r in enumerate(rows):
  require(r['ordinal'] == i and type(r['accepted']) is bool, 'Invalid row ordinal/acceptance')
  b, a = r['before'], r['after']; price = r['source_unit_price']; t = r['type']; action = r['action']
  require(type(price) is int and price >= 0, 'Invalid source price')
  for s in (b, a):
   require(s['metadata_valid'] is True and s['wallet'] >= 0 and s['bank'] >= 0, 'Invalid owned state or negative cash')
  require(r['item_count_before'] == sum(o['type'] == t for o in b['objects']), 'Before item count differs')
  require(r['item_count_after'] == sum(o['type'] == t for o in a['objects']), 'After item count differs')
  require(action in ('purchase', 'sale', 'inn_room', 'deposit', 'withdraw'), 'Unknown transaction')
  if not r['accepted']:
   require(a == b, 'Refused transaction mutated owned state'); continue
  dw, db = a['wallet']-b['wallet'], a['bank']-b['bank']
  require(a['tier'] == b['tier'], 'Transaction changed progression')
  if action in ('purchase', 'sale'):
   buy = action == 'purchase'; selection = r['selection']
   require(db == 0 and dw == (-price if buy else price), 'Trade cash arithmetic differs')
   if buy:
    require(a['objects'][:-1] == b['objects'] and len(a['objects']) == len(b['objects'])+1, 'Purchase changed retained objects')
    require(a['objects'][-1] == {'type':t,'accessory':0,'recorded':False}, 'Purchase accessory provenance differs')
   else:
    require(0 <= selection < len(b['objects']) and b['objects'][selection]['type'] == t, 'Sale selection differs')
    require(a['objects'] == b['objects'][:selection]+b['objects'][selection+1:], 'Sale changed retained objects')
  else:
   for key in ('objects','ready','hand','worn','jewelry','identified','identification_recorded'):
    require(a[key] == b[key], f'{action} changed ownership {key}')
   if action == 'inn_room':
    require(r['selection'] in range(4) and price == (0,200,1000,2000)[r['selection']] and dw == -price and db == 0, 'Inn price/arithmetic differs')
   else:
    require(r['selection'] in range(4) and price == (1000,100,10,1)[r['selection']], 'Bank denomination differs')
    require(dw+db == 0 and (dw <= 0 if action == 'deposit' else dw == price), 'Bank conservation differs')
  wallet += dw; bank += db
 require(wallet == v['net_wallet_delta'] and bank == v['net_bank_delta'], 'Ledger aggregate cash differs')
 return {'rows':len(rows), 'accepted':sum(r['accepted'] for r in rows), 'net_wallet_delta':wallet, 'net_bank_delta':bank}

def validate_stage(audit, proof, predecessor):
 proof = Path(proof).resolve(); inv = audit.json(proof/'Invocation.json'); process = audit.json(proof/'ProcessExit.json')
 require(process.get('observedExitCode') == 0 and process.get('timedOut') is False and process.get('originalSavesPreserved') is True, 'Native process incomplete or source saves modified')
 args = inv['arguments']; require(isinstance(args, list) and all(isinstance(x,str) for x in args), 'Missing exact argv')
 execs = [x for x in args if x.startswith('-ExecCmds=')]
 require(len(execs) == 1, 'Ambiguous review invocation')
 match = re.fullmatch(r'-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview (\w+) (.+)/Review.png 512', execs[0])
 require(match is not None and match[1] in MODES, 'Unrecognized prepared mode or injected console action')
 mode = match[1]; start, quests, report = MODES[mode]
 allowed_flags = {'-game','-unattended','-NoEOS','-nosound','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewNamedTactics','-TestExit=Native WAD port review finished','-UDPMESSAGING_TRANSPORT_ENABLE=0','-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnableTransport=False','-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnabledByDefault=False','-ini:Engine:[/Script/TcpMessaging.TcpMessagingSettings]:EnableTransport=False'}
 for arg in args:
  require(arg in allowed_flags or arg == execs[0] or arg.startswith(('-UserDir=','-abslog=','/Game/Maps/WadTown?WadLoad=')) or arg.endswith('/UnrealAA.uproject'), f'Unrecognized argument (not silently accepted): {arg}')
 require(Path(match[2]).resolve() == proof, 'Native output directory differs')
 require(args.count(f'/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown{start}Review') == 1, 'Wrong earned Town entry alias')
 require(not any(x.lower().startswith(('-wadreviewcontinue','-wadreviewfirewand')) or '?' in x and not x.startswith('/Game/Maps/WadTown?WadLoad=') for x in args), 'Noncanonical advancement arguments')
 profile = Path(inv['profile']).resolve()
 require(profile.name.startswith('Loop13-') and args.count('-UserDir='+inv['profile']) == 1, 'Isolated profile mismatch')
 require(re.fullmatch('[0-9a-fA-F]{40}', inv['sourceCommit']) and re.fullmatch('[0-9a-fA-F]{64}', inv['moduleSha256']), 'Missing source/module identity')
 originals = inv['originalSaveHashes']; require(isinstance(originals,list) and originals, 'Missing original save census')
 source = {}
 for row in originals:
  p = audit.file(row['Path']); require(sha(p) == row['Hash'].lower(), f'Original earned source changed: {p}')
  require(p.name not in source, 'Duplicate source alias'); source[p.name] = p
 slot = f'NativeWadCampaignTown{start}Review.sav'
 require(slot in source and sha(source[slot]) == sha(audit.file(predecessor)), 'Earned predecessor alias hash does not match source')
 cloned = audit.file(profile/'Saved'/'SaveGames'/slot)
 require(sha(cloned) == sha(source[slot]), 'Entry alias changed inside cloned profile')
 journey = audit.json(proof/report)
 require(journey.get('passed') is True and journey.get('complete') is True, 'Native semantic journey did not complete')
 ledger = ledger_check(journey['town_transactions'])
 logargs = [x[len('-abslog='):] for x in args if x.startswith('-abslog=')]
 require(len(logargs) == 1, 'Missing unambiguous native log')
 text = audit.file(logargs[0]).read_text(encoding='utf-8-sig', errors='replace')
 require('Native WAD port review finished' in text and 'Native WAD walk review failed' not in text, 'Native failure or missing completion marker')
 aliases = []
 for quest in quests:
  gold, xp = REWARDS[quest]
  require(f'Verified campaign quest {quest} turn-in: {gold} gold, {xp} experience.' in text, f'No native exact Q{quest} turn-in witness')
  name = f'NativeWadCampaignTown{quest}Review.sav'
  require(name not in source, f'Output Q{quest} alias was already carried into this attempt; provenance ambiguous')
  p = audit.file(profile/'Saved'/'SaveGames'/name)
  require(p.stat().st_size > 0, 'Empty generated Town alias')
  aliases.append({'quest':quest,'path':str(p),'sha256':sha(p)})
 require('journey completed through original Store purchases' in text, 'Missing prepared-chain terminal marker')
 return {'mode':mode,'proof':str(proof),'source_commit':inv['sourceCommit'],'module_sha256':inv['moduleSha256'],'entry_alias':str(source[slot]),'entry_sha256':sha(source[slot]),'town_aliases':aliases,'town_ledger':ledger}, Path(aliases[-1]['path'])

def evidence_bundle(audit, proof, extra_review_flags=()):
 proof=Path(proof).resolve(); inv=audit.json(proof/'Invocation.json'); result=audit.json(proof/'ProcessExit.json')
 require(result.get('observedExitCode') == 0 and result.get('timedOut') is False and result.get('originalSavesPreserved') is True, 'Earned continuation process/immutability guard failed')
 source={}
 for row in inv['originalSaveHashes']:
  f=audit.file(row['Path']); require(sha(f)==row['Hash'].lower(), 'Protected earned source changed')
  require(f.name not in source, 'Duplicate protected source alias'); source[f.name]=f
 require(source, 'Missing original source census')
 args=inv['arguments']; logs=[x[8:] for x in args if x.startswith('-abslog=')]
 allowed={'-game','-unattended','-NoEOS','-nosound','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-nullrhi','-RenderOffscreen','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewNamedTactics','-TestExit=Native WAD port review finished','-UDPMESSAGING_TRANSPORT_ENABLE=0','-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnableTransport=False','-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnabledByDefault=False','-ini:Engine:[/Script/TcpMessaging.TcpMessagingSettings]:EnableTransport=False'} | set(extra_review_flags)
 for arg in args:
  require(arg in allowed or arg.startswith(('-UserDir=','-abslog=','-ExecCmds=','/Game/Maps/')) or arg.endswith('/UnrealAA.uproject'), 'Unexpected earned continuation argument: '+arg)
  if arg.lower().startswith('-wadreview'):
   require(arg in ('-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewNamedTactics')+tuple(extra_review_flags), 'Unexpected review/resource override in earned continuation')
 require(len(logs)==1, 'Missing exact continuation log')
 text=audit.file(logs[0]).read_text(encoding='utf-8-sig',errors='replace')
 require('Native WAD port review finished' in text, 'Missing native finish marker')
 require(re.fullmatch('[0-9a-fA-F]{40}',inv['sourceCommit']) and re.fullmatch('[0-9a-fA-F]{64}',inv['moduleSha256']), 'Missing continuation build identity')
 profile=Path(inv['profile']).resolve(); require(profile.name.startswith('Loop13-') and args.count('-UserDir='+inv['profile'])==1, 'Nonisolated continuation profile')
 return proof,inv,source,text,profile

def validate_q3_remainder(audit, partial, resume, seed):
 """A failed original attempt supplies earned prefix, not a whole-Q3 pass."""
 p,inv,source,text,profile=evidence_bundle(audit,partial)
 require('/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown2Review' in inv['arguments'], 'Partial Q3 did not start from Town2')
 require(any('AA.ExportNativeWadPortReview undeadpreparedchain ' in x for x in inv['arguments']), 'Unexpected original Q3 prefix mode')
 require('NativeWadCampaignTown2Review.sav' in source and sha(source['NativeWadCampaignTown2Review.sav'])==sha(seed), 'Q3 prefix Town2 lineage differs')
 require(sha(audit.file(profile/'Saved/SaveGames/NativeWadCampaignTown2Review.sav'))==sha(seed), 'Cloned prefix Town2 changed')
 require('NativeWadCampaignL12Review.sav' not in source, 'Prefix already carried an L12 alias; provenance ambiguous')
 for level in (231,75,10,12):require(f'Verified campaign arrival at L{level}.' in text, f'Q3 prefix missing native L{level} arrival')
 failure=re.findall(r'Native WAD walk review failed[^\r\n]*',text)
 require(len(failure)==1 and 'L12 step ' in failure[0], 'Original partial attempt failure is not the documented L12 stop')
 decisions=audit.json(p/'Campaign-preparation.json')['decisions']
 ready=[d for d in decisions if d.get('target_quest')==3 and d.get('state')==1 and d.get('deficit_copper')==0 and d.get('preparation',{}).get('decision')=='Ready']
 require(ready, 'Missing actual Q3 source supply Ready decision')
 detail=ready[-1]['preparation']; require(detail.get('missing_items')==[] and detail.get('paid_copper',-1)>=0, 'Incomplete original supply evidence')
 earned=audit.file(profile/'Saved/SaveGames/NativeWadCampaignL12Review.sav')
 preservation=audit.json(p/'FailurePreservation.json')
 require(preservation.get('failed') is True and preservation.get('originalSavesUnchanged') is True and preservation['sha256']['NativeWadCampaignL12Review.sav']==sha(earned), 'Preserved earned L12 alias differs from recorded original attempt')
 r,rinv,rsource,rtext,rprofile=evidence_bundle(audit,resume)
 args=rinv['arguments']; require('/Game/Maps/L12?WadLoad=NativeWadCampaignL12Review' in args and '-WadReviewNamedTactics' in args, 'L12 continuation is not exact earned route/tactics mode')
 require([x for x in args if x.startswith('/Game/')] == ['/Game/Maps/L12?WadLoad=NativeWadCampaignL12Review'], 'Additional replay travel/stat options are not accepted')
 execs=[x for x in args if x.startswith('-ExecCmds=')]
 require(len(execs)==1 and re.fullmatch(r'-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview campaignl12chain (.+)/Review.png 512',execs[0]), 'Unexpected L12 continuation console commands')
 match=re.fullmatch(r'-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview campaignl12chain (.+)/Review.png 512',execs[0]); require(Path(match[1]).resolve()==r, 'L12 output identity differs')
 require('NativeWadCampaignL12Review.sav' in rsource and sha(rsource['NativeWadCampaignL12Review.sav'])==sha(earned), 'Replay did not clone exact earned prefix L12 alias')
 require(sha(audit.file(rprofile/'Saved/SaveGames/NativeWadCampaignL12Review.sav'))==sha(earned), 'Replay entry alias was changed')
 require('Native WAD walk review failed' not in rtext and 'Verified campaign quest 3 turn-in: 50 gold, 0 experience.' in rtext, 'L12 continuation did not pass source Q3 turn-in')
 require('NativeWadCampaignTown3Review.sav' not in rsource, 'Replay carried old Town3; output provenance ambiguous')
 town=audit.file(rprofile/'Saved/SaveGames/NativeWadCampaignTown3Review.sav'); require(town.stat().st_size>0, 'Empty Town3 output')
 return {'mode':'earnedq3prefix+l12chain','prefix_proof':str(p),'prefix_failed':True,'prefix_failure':failure[0],'prefix_source_commit':inv['sourceCommit'],'prefix_module_sha256':inv['moduleSha256'],'prefix_supply_decision':ready[-1],'earned_l12_alias':str(earned),'earned_l12_sha256':sha(earned),'proof':str(r),'source_commit':rinv['sourceCommit'],'module_sha256':rinv['moduleSha256'],'town_aliases':[{'quest':3,'path':str(town),'sha256':sha(town)}],'limits':['Original failed attempt persisted its Ready/paid preparation decision, not its full Town transaction ledger. No independent row-level price/ownership audit is claimed for that prefix.','campaignl12chain has no dedicated journey completion JSON; exact native success/reward log plus new saved Town3 and protected earned alias lineage are used.']},town

def validate_q4_remainder(audit, partial, resume, predecessor, contract_path):
 contract=audit.json(contract_path)
 # Read-only metadata pins actual evidence and exact supported native contract;
 # callers cannot use a custom flag list to weaken the guarded resume rules.
 require(contract.get('schema')==1 and contract.get('quest')==4 and contract.get('mode')=='campaignl44chain'
  and contract.get('map')=='L44' and contract.get('entry_slot')=='NativeWadCampaignFailureReview'
  and contract.get('required_flags')==['-WadReviewNamedTactics','-WadReviewL44BossResume'], 'Unsupported Q4 resume contract metadata')
 p,inv,source,text,profile=evidence_bundle(audit,partial)
 require(str(p)==str(Path(contract['prefix_proof']).resolve()), 'Q4 prefix differs from pinned evidence')
 require(sha(audit.file(p/'Invocation.json'))==contract['prefix_invocation_sha256'], 'Q4 prefix invocation differs from pinned contract')
 require('/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown3Review' in inv['arguments'], 'Q4 prefix did not start from Town3')
 require(any('AA.ExportNativeWadPortReview templepreparedchain ' in x for x in inv['arguments']), 'Q4 prefix mode differs')
 name='NativeWadCampaignTown3Review.sav'
 require(name in source and sha(source[name])==sha(predecessor), 'Q4 prefix lacks exact predecessor Town3 lineage')
 require(sha(audit.file(profile/'Saved/SaveGames'/name))==sha(predecessor), 'Q4 cloned Town3 changed')
 for level in (51,52,41,44):require(f'Verified campaign arrival at L{level}.' in text, f'Q4 prefix missing native L{level} arrival')
 failure=re.findall(r'Native WAD walk review failed[^\r\n]*',text)
 require(len(failure)==1 and 'L44 step 27 ' in failure[0], 'Q4 prefix is not documented boss failure')
 require('Campaign failure checkpoint saved under the normal settled-player save guard.' in text, 'No native failure checkpoint save witness')
 decisions=audit.json(p/'Campaign-preparation.json')['decisions']
 ready=[d for d in decisions if d.get('target_quest')==4 and d.get('state')==1 and d.get('deficit_copper')==0 and d.get('preparation',{}).get('decision')=='Ready']
 require(ready and ready[-1]['preparation'].get('missing_items')==[] and ready[-1]['preparation'].get('paid_copper',-1)>=0, 'Missing actual paid Q4 preparation Ready decision')
 earned=audit.file(profile/'Saved/SaveGames/NativeWadCampaignFailureReview.sav')
 require(sha(earned)==contract['entry_sha256'], 'Original exact Q4 failure alias changed')
 if earned.name in source:require(sha(earned)!=sha(source[earned.name]), 'Q4 failure alias was carried unchanged rather than newly saved')
 r,rinv,rsource,rtext,rprofile=evidence_bundle(audit,resume,('-WadReviewL44BossResume',))
 args=rinv['arguments']
 require([x for x in args if x.startswith('/Game/')]==['/Game/Maps/L44?WadLoad=NativeWadCampaignFailureReview'], 'Q4 replay did not load exact failure alias/map')
 require(all(args.count(f)==1 for f in contract['required_flags']), 'Missing exact guarded Q4 resume flag')
 execs=[x for x in args if x.startswith('-ExecCmds=')]
 match=re.fullmatch(r'-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview campaignl44chain (.+)/Review.png 512',execs[0]) if len(execs)==1 else None
 require(match is not None and Path(match[1]).resolve()==r, 'Unexpected Q4 continuation console mode/output')
 require(earned.name in rsource and sha(rsource[earned.name])==sha(earned), 'Q4 replay lacks exact protected failure-entry lineage')
 require(sha(audit.file(rprofile/'Saved/SaveGames'/earned.name))==sha(earned), 'Q4 replay entry alias changed')
 require('Native WAD walk review failed' not in rtext and 'Verified campaign quest 4 turn-in: 35 gold, 200000 experience.' in rtext, 'Q4 replay did not complete exact native reward and turn-in')
 require(re.search(r'LogTemp:\s+(?:Error|Fatal):',rtext) is None and 'Fatal error:' not in rtext, 'Native Q4 continuation logged an error')
 require('NativeWadCampaignTown4Review.sav' not in rsource, 'Q4 replay carried old Town4 alias')
 town=audit.file(rprofile/'Saved/SaveGames/NativeWadCampaignTown4Review.sav'); require(town.stat().st_size>0, 'Empty Q4 Town return alias')
 return {'mode':'earnedq4prefix+l44bosschain','prefix_proof':str(p),'prefix_failed':True,'prefix_failure':failure[0],'prefix_source_commit':inv['sourceCommit'],'prefix_module_sha256':inv['moduleSha256'],'prefix_supply_decision':ready[-1],'earned_failure_alias':str(earned),'earned_failure_sha256':sha(earned),'proof':str(r),'source_commit':rinv['sourceCommit'],'module_sha256':rinv['moduleSha256'],'resume_contract':str(Path(contract_path).resolve()),'town_aliases':[{'quest':4,'path':str(town),'sha256':sha(town)}],'limits':['Failed Q4 prefix persisted its paid preparation Ready decision, not a complete Town transaction ledger; no independent row-level prefix price/ownership audit is claimed.','Guarded campaignl44chain emits no prepared journey JSON. Exact native reward/finish without route failure and newly produced Town4 establish bounded completion, with exact earned entry provenance.']},town

def validate_q5_remainder(audit, partial, resume, predecessor, contract_path):
 contract=audit.json(contract_path)
 require(contract.get('schema')==1 and contract.get('quest')==5 and contract.get('mode')=='campaignl74chain'
  and contract.get('map')=='L74' and contract.get('entry_slot')=='NativeWadCampaignL74Review'
  and contract.get('required_flags')==['-WadReviewNamedTactics'], 'Unsupported exact Q5 entry replay contract')
 p,inv,source,text,profile=evidence_bundle(audit,partial)
 require(str(p)==str(Path(contract['prefix_proof']).resolve()) and sha(audit.file(p/'Invocation.json'))==contract['prefix_invocation_sha256'], 'Q5 prefix identity differs from pinned source')
 require('/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown4Review' in inv['arguments'], 'Q5 prefix did not load exact Town4')
 require(any('AA.ExportNativeWadPortReview lostcitypreparedchain ' in x for x in inv['arguments']), 'Q5 prefix mode differs')
 name='NativeWadCampaignTown4Review.sav'
 require(name in source and sha(source[name])==sha(predecessor), 'Q5 lacks exact earned predecessor Town4 lineage')
 require(sha(audit.file(profile/'Saved/SaveGames'/name))==sha(predecessor), 'Q5 prefix cloned Town4 changed')
 require('Verified campaign arrival at L74.' in text, 'Q5 prefix lacks native actual L74 arrival')
 failure=re.findall(r'Native WAD walk review failed[^\r\n]*',text)
 require(len(failure)==1 and 'L74 step 10 ' in failure[0], 'Q5 prefix is not documented Walk10 failure')
 decisions=audit.json(p/'Campaign-preparation.json')['decisions']
 ready=[d for d in decisions if d.get('target_quest')==5 and d.get('state')==1 and d.get('deficit_copper')==0 and d.get('preparation',{}).get('decision')=='Ready']
 require(ready and ready[-1]['preparation'].get('missing_items')==[] and ready[-1]['preparation'].get('paid_copper',-1)>=0, 'Missing Q5 paid preparation Ready witness')
 earned=audit.file(profile/'Saved/SaveGames/NativeWadCampaignL74Review.sav')
 require(earned.name not in source and sha(earned)==contract['entry_sha256'], 'Original new Q5 L74 entry provenance differs')
 r,rinv,rsource,rtext,rprofile=evidence_bundle(audit,resume)
 args=rinv['arguments']
 require([x for x in args if x.startswith('/Game/')]==['/Game/Maps/L74?WadLoad=NativeWadCampaignL74Review'], 'Q5 replay map/earned alias differs')
 require(args.count('-WadReviewNamedTactics')==1, 'Q5 requires normal named tactics')
 execs=[x for x in args if x.startswith('-ExecCmds=')]
 match=re.fullmatch(r'-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview campaignl74chain (.+)/Review.png 512',execs[0]) if len(execs)==1 else None
 require(match is not None and Path(match[1]).resolve()==r, 'Q5 replay mode/output or console commands differ')
 require(earned.name in rsource and sha(rsource[earned.name])==sha(earned), 'Q5 replay did not protect exact original earned L74 bytes')
 require(sha(audit.file(rprofile/'Saved/SaveGames'/earned.name))==sha(earned), 'Q5 replay entry alias changed')
 require('Native WAD walk review failed' not in rtext and 'Verified campaign quest 5 turn-in: 75 gold, 0 experience.' in rtext, 'Q5 did not complete exact native Town reward')
 require(re.search(r'LogTemp:\s+(?:Error|Fatal):',rtext) is None and 'Fatal error:' not in rtext, 'Q5 continuation logged a native error')
 require('NativeWadCampaignTown5Review.sav' not in rsource, 'Q5 replay carried an old Town5 alias')
 town=audit.file(rprofile/'Saved/SaveGames/NativeWadCampaignTown5Review.sav');require(town.stat().st_size>0,'Empty Q5 Town return alias')
 return {'mode':'earnedq5prefix+l74chain','prefix_proof':str(p),'prefix_failed':True,'prefix_failure':failure[0],'prefix_source_commit':inv['sourceCommit'],'prefix_module_sha256':inv['moduleSha256'],'prefix_supply_decision':ready[-1],'earned_l74_alias':str(earned),'earned_l74_sha256':sha(earned),'proof':str(r),'source_commit':rinv['sourceCommit'],'module_sha256':rinv['moduleSha256'],'resume_contract':str(Path(contract_path).resolve()),'town_aliases':[{'quest':5,'path':str(town),'sha256':sha(town)}],'limits':['Failed Q5 prefix persisted its paid Ready decision, not a full exported Town transaction ledger. No independent row-level prefix price/ownership claim.','campaignl74chain emits no prepared journey JSON: exact native reward/finish without error and newly generated Town5 provide bounded completion evidence.']},town

def main():
 p=argparse.ArgumentParser(description=__doc__); p.add_argument('--seed-town2',type=Path,required=True); p.add_argument('--proof',type=Path,action='append',default=[]); p.add_argument('--q3-partial',type=Path); p.add_argument('--q3-resume',type=Path); p.add_argument('--q4-partial',type=Path); p.add_argument('--q4-resume',type=Path); p.add_argument('--q4-contract',type=Path); p.add_argument('--q5-partial',type=Path); p.add_argument('--q5-resume',type=Path); p.add_argument('--q5-contract',type=Path,default=Path('Saved/AgentWork/Q5-L74Entry-Contract.json')); p.add_argument('--output',type=Path,required=True); p.add_argument('--single',action='store_true',help='Audit one explicitly earned chain only; makes no Q3..Q6 completion claim')
 args=p.parse_args(); require(not args.output.exists(), 'Immutable acceptance output already exists')
 audit=Audit(); seed=audit.file(args.seed_town2); predecessor=seed; stages=[]
 require(bool(args.q3_partial)==bool(args.q3_resume), 'Both original Q3 prefix and successful L12 resume proof are required')
 if args.q3_partial:
  stage,predecessor=validate_q3_remainder(audit,args.q3_partial,args.q3_resume,seed); stages.append(stage)
 require(bool(args.q4_partial)==bool(args.q4_resume)==bool(args.q4_contract), 'Q4 requires prefix, guarded resume and pinned read-only contract together')
 if args.q4_partial:
  stage,predecessor=validate_q4_remainder(audit,args.q4_partial,args.q4_resume,predecessor,args.q4_contract); stages.append(stage)
 require(bool(args.q5_partial)==bool(args.q5_resume), 'Q5 requires original partial prefix and successful entry replay together')
 if args.q5_partial:
  stage,predecessor=validate_q5_remainder(audit,args.q5_partial,args.q5_resume,predecessor,args.q5_contract); stages.append(stage)
 for proof in args.proof:
  stage, predecessor=validate_stage(audit,proof,predecessor); stages.append(stage)
 if not args.single:
  modes=[x['mode'] for x in stages]
  prefix_ok=len(modes)>=2 and modes[0] in ('undeadpreparedchain','earnedq3prefix+l12chain') and modes[1] in ('templepreparedchain','earnedq4prefix+l44bosschain')
  require(prefix_ok and (modes[2:]==['lostcitypreparedchain'] or modes[2:]==['earnedq5prefix+l74chain','destructionpreparedchain']), 'Full remainder must be exact Q3 then Q4 then Q5/Q6 earned chain')
 require(stages, 'No chain evidence supplied')
 output={'schema':1,'passed':True,'scope':'Earned isolated prepared-chain evidence; not a fresh Shipping campaign or human certification.','complete_q3_q6':not args.single,'seed_alias':str(seed),'seed_sha256':sha(seed),'stages':stages,'inputs_sha256':audit.inputs,'limits':['Original catalog prices/rewards are validated natively before completion JSON; Python independently checks ownership/cash arithmetic and exact native return markers.','Save lineage is exact bytes plus recorded native completion, not independent binary save semantic decoding.','Different source/module builds remain explicit per stage; no coherent final Shipping payload claim.']}
 args.output.parent.mkdir(parents=True,exist_ok=True)
 with args.output.open('x',encoding='utf-8') as f: json.dump(output,f,indent=2); f.write('\n')
 print(str(args.output))

if __name__ == '__main__':
 try: main()
 except (ValueError, KeyError, TypeError, OSError, json.JSONDecodeError) as e:
  raise SystemExit('Earned remainder acceptance FAILED: '+str(e))
