#!/usr/bin/env python3
"""Read-only acceptance of one isolated pre-package Editor118 full regression + damage journal.

Run only after the coordinator launches the prepared wrapper. Unit fixtures are
not campaign progression. Typed/health/defeat rows are stages, never damage sums.
Writes one exclusive result, source-bound producer copies, and compressed raw log.
"""
import argparse
import datetime as dt
import gzip
import hashlib
import json
import math
from pathlib import Path
import re
import sys

ROOT=Path(__file__).resolve().parents[2]
PRIVATE='Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/'
MODULES=['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll',
         'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginalTests.dll']

def need(ok,message):
    if not ok:raise ValueError(message)

def sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as stream:
        for block in iter(lambda:stream.read(1024*1024),b''):h.update(block)
    return h.hexdigest()

def read(path):return json.loads(Path(path).read_text(encoding='utf-8-sig'))
def same(a,b):return str(Path(a).resolve()).casefold()==str(Path(b).resolve()).casefold()
def utc(value):
    result=dt.datetime.fromisoformat(value.replace('Z','+00:00'))
    need(result.tzinfo is not None,'Timestamp lacks timezone');return result
def number(value):return type(value) in (int,float) and math.isfinite(value)
def identity(row):return tuple(row[k] for k in ('process_id','frame','world','player'))

def journal_witness(path,pid):
    raw=path.read_bytes();need(raw and raw.endswith(b'\n'),'Journal missing or has an incomplete final line')
    lines=raw.decode('utf-8').splitlines();events=[];counts={};last_monotonic=None
    powers=('fire','acid','poison','electricity','piercing','mana_drain','invulnerable','death_ward')
    for ordinal,line in enumerate(lines,1):
        need(line.strip(),'Journal contains a blank event')
        row=json.loads(line)
        need(row.get('schema')==1 and row.get('event') in ('typed_damage','encounter_health','defeat_entry'),'Journal event schema differs')
        need(row.get('process_id')==pid and row.get('owner')=='unknown' and row.get('owner_known') is False,'Journal PID/explicit unknown owner differs')
        utc(row['utc'])
        for key in ('map','world','player','entered_runes'):
            need(isinstance(row.get(key),str) and (key=='entered_runes' or row[key]),'Journal missing string '+key)
        for key in ('frame','movement_mode','health','mana','max_health','max_mana','ready_slot','ready_item','mouse_hand_slot','mouse_hand_item','resistance_mask','incoming_raw'):
            need(type(row.get(key)) is int,'Journal missing integer '+key)
        for key in ('world_seconds','real_monotonic_seconds','flight_seconds','spirit_shield_seconds'):
            need(number(row.get(key)),'Journal missing finite number '+key)
        need(last_monotonic is None or row['real_monotonic_seconds']>=last_monotonic,'Journal order moved backwards')
        last_monotonic=row['real_monotonic_seconds']
        for key in ('can_fly','grounded','defeated','inventory_open'):
            need(type(row.get(key)) is bool,'Journal missing bool '+key)
        for key in ('position','velocity'):
            need(isinstance(row.get(key),dict) and all(number(row[key].get(axis)) for axis in ('x','y','z')),'Journal vector invalid')
        need(isinstance(row.get('resistance_powers'),dict) and all(type(row['resistance_powers'].get(k)) is int for k in powers),'Journal resistance powers missing')
        if row['event']=='typed_damage':
            need(row.get('before_mana_and_health_application') is True
                 and row.get('resolution') in ('resolved','special_control','invulnerable'),'Typed stage boundary invalid')
            need(all(type(row.get(k)) is int for k in ('incoming_mask','resolved_health_damage','resolved_mana_damage','resolved_poison','rolled_armor_class')),'Typed damage fields missing')
            need(0<=row['incoming_mask']<=255,'Typed incoming mask invalid')
        else:
            need(row.get('before_defeat_priming') is True and row.get('incoming_mask_known') is False,'Raw/defeat stage misrepresents mask or boundary')
            if row['event']=='encounter_health':
                need(all(type(row.get(k)) is int for k in ('health_before','health_after','mana_before','mana_after','actual_health_loss')),'Raw health stage fields missing')
                need(row['health']==row['health_after'] and row['mana']==row['mana_after']
                     and row['actual_health_loss']==max(0,row['health_before']-row['health_after']),'Actual raw health delta differs')
            else:
                need(row['health']==0 and row['defeated'] is False,'Defeat entry lost actual pre-prime health/liveness')
        events.append(row);counts[row['event']]=counts.get(row['event'],0)+1
    need(all(counts.get(k,0)>0 for k in ('typed_damage','encounter_health','defeat_entry')),'Required actual damage stage was not exercised')
    typed_pair=None;defeat_pair=None
    for index,(before,after) in enumerate(zip(events,events[1:])):
        if identity(before)!=identity(after):continue
        if before['event']=='typed_damage' and before['resolution']=='resolved' and after['event']=='encounter_health':
            if (before['resolved_health_damage']>0 and after['incoming_raw']==before['resolved_health_damage']
                and after['health_before']==before['health'] and before['resolved_mana_damage']==0
                and after['mana_before']==before['mana'] and typed_pair is None):
                typed_pair={'line_numbers':[index+1,index+2],'events':[before,after]}
        if before['event']=='encounter_health' and after['event']=='defeat_entry':
            if (before['health_before']>0 and before['health_after']==0 and before['actual_health_loss']>0
                and after['health']==0 and before['mana_after']==after['mana'] and before['incoming_raw']==after['incoming_raw']
                and after['max_health']>0 and after['mana']!=after['max_mana']//2 and defeat_pair is None):
                defeat_pair={'line_numbers':[index+1,index+2],'events':[before,after]}
    need(typed_pair is not None,'No coherent actual typed-to-health witness')
    need(defeat_pair is not None,'No actual lethal pre-prime health AND non-primed mana witness')
    return {'rows':len(events),'event_counts':counts,'typed_to_health_witness':typed_pair,'lethal_before_prime_witness':defeat_pair,
            'damage_totals_computed':False,'stages_not_summed':True,'owner_attributed':False}

def verify(proof):
    inv=read(proof/'Invocation.json');process=read(proof/'ProcessExit.json')
    expected=inv['expectedTests']
    need(type(expected) is int and 449<=expected<=1000,'Invalid declared regression count')
    need(inv.get('name')=='Journal118Regression02' and inv.get('declaredEditorBuild')=='Editor118' and inv.get('initiallyEmpty') is True,'Wrong isolated regression identity')
    need(proof.name==inv['name'] and proof.parent.name=='SinglePlayer-20261225','Wrong regression proof path')
    profile=Path(inv['profile']);need(same(profile,ROOT/'Saved/Loop13-Journal118Regression02-ShippingRehearsal'),'Unit fixtures use another profile')
    need(type(process.get('observedExitCode')) is int and process['observedExitCode']==0 and process.get('pid')==inv.get('pid')
         and process.get('nativeLaunched') is True and process.get('timedOut') is False and process.get('forcedStop') is False,'No actual normal native exit')
    need(process.get('sourceAndModulesUnchanged') is True and process.get('historicalClassMatrixRestored') is True
         and process.get('damageJournalArchived') is True and process.get('errors')==[],'Native journal/source/historical report lifecycle failed')
    need(utc(process['finishedUtc'])>=utc(inv['startedUtc']) and (utc(process['finishedUtc'])-utc(inv['startedUtc'])).total_seconds()<=inv['timeoutMinutes']*60+15,'Bounded process chronology differs')
    snapshot=read(proof/'Editor118-SourceInputs.json')
    source_prefix='Plugins/AmuletsAndArmorPort/Source/'
    actual_source_names={path.relative_to(ROOT).as_posix() for path in (ROOT/source_prefix).rglob('*') if path.is_file()}
    need(actual_source_names=={name for name in snapshot['files'] if name.startswith(source_prefix)},'Snapshot must include every actual plugin Source file, including .cc and .inl')
    need(sha(proof/'Editor118-SourceInputs.json')==inv['sourceSnapshotSha256']==sha(inv['sourceSnapshot'])
         and snapshot['head']==inv['snapshotHead'],'Consumed Editor118 snapshot binding differs')
    for key in MODULES:need(key in snapshot['modules'],'Missing path-keyed module '+key)
    need(inv['moduleHashes']==snapshot['modules'],'Invocation modules differ from actual snapshot')
    for group in ('files','modules'):
        for relative,digest in snapshot[group].items():need(sha(ROOT/relative)==digest.lower(),'Current consumed source/module differs: '+relative)
    for filename in ('NativeWadReviewProgress.h','NativeWadReviewProgress.cpp','NativeWadPlayer.cpp'):
        need(sha(proof/'LoadedSource'/filename)==snapshot['files'][PRIVATE+filename].lower(),'Archived consumed journal source differs')
    need(sha(inv['executable'])==inv['executableSha256'],'Actual automation executable differs')
    args=inv['arguments']
    for required in ('-WadReviewProgress','-nosound','-nullrhi','-NoZenAutoLaunch','-FixedSeed','-FORCELOGFLUSH',
                     '-ExecCmds=Automation RunTests AAOriginal.WAD','-TestExit=Automation Test Queue Empty'):
        need(args.count(required)==1,'Missing/duplicated actual unit automation argument '+required)
    need(any(x.lower().startswith('-userdir=') and same(x.split('=',1)[1],profile) for x in args),'Wrong actual unit-fixture UserDir')
    need(not any('WadShippingRehearsal=' in x or re.search(r'Wad(?:Items|XP|Load|Health|Mana|Attributes)=',x,re.I) for x in args),'Campaign/resources supplied to unit regression wrapper')
    for name,key in [('run_journal118_regressions02.ps1','runnerSha256'),('verify_journal118_regressions02.py','verifierSha256')]:
        need(sha(proof/'ExecutionProducers'/name)==inv[key]==sha(Path(__file__).with_name(name)),'Consumed regression producer differs')
    matrix_path=Path(inv['matrixPath'])
    if inv['matrixExisted']:
        need(sha(matrix_path)==inv['matrixBeforeSha256']==sha(proof/'ClassMatrix-Before.json'),'Historical ClassMatrix bytes were not restored')
    else:need(not matrix_path.exists(),'Previously absent historical ClassMatrix was left modified')
    matrix=read(proof/'ClassMatrix-NativeEvidence.json')
    need(matrix.get('passed') is True and matrix.get('classes')==11 and len(matrix.get('rows',[]))==11,'Actual new ClassMatrix unit evidence failed')
    log=Path(inv['log']);raw=log.read_bytes();text=raw.decode('utf-8-sig',errors='replace')
    tests=[dict(result=x[0],name=x[1],path=x[2]) for x in re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{([^}]+)\} Path=\{([^}]+)\}',text)]
    starts=re.findall(r'Test Started\. Name=\{[^}]+\} Path=\{([^}]+)\}',text)
    queue=re.findall(r'Automation Test Queue Empty (\d+) tests performed',text)
    crash=bool(re.search(r'Unhandled Exception|=== Critical error|LogWindows: Error: Fatal error',text))
    need(len(queue)==1 and int(queue[0])==expected and len(tests)==expected and len(set(starts))==expected
         and sorted(starts)==sorted(x['path'] for x in tests) and all(x['result']=='Success' for x in tests) and not crash,'Declared full regression completion failed')
    journal=proof/'ReviewDamage.jsonl'
    need(same(inv['damageJournal'],profile/'Saved/ReviewDamage.jsonl') and sha(journal)==sha(inv['damageJournal']),'Archived journal differs from actual unit profile')
    witness=journal_witness(journal,inv['pid'])
    need(not re.search(r'Could not (?:serialize|open|append) the opt-in damage journal',text),'Native reported journal persistence failure')
    return {'schema':1,'passed':True,'complete':True,'scope':f'All {expected} isolated native unit/fixture regressions and real damage journal stage witnesses only; no campaign progress, fresh Shipping, installer, rendered, or flag-off runtime proof.',
            'native_exit_code':0,'tests_passed':expected,'native_crash':False,'source_snapshot_sha256':sha(proof/'Editor118-SourceInputs.json'),
            'module_hashes':snapshot['modules'],'source_files_verified':len(snapshot['files']),
            'historical_class_matrix_restored':True,'journal_sha256':sha(journal),'journal':witness,
            'log_sha256':sha(log),'campaign_progress_claimed':False,'disabled_output_runtime_proof_claimed':False,
            'files':[{'path':str(p),'sha256':sha(p)} for p in (proof/'Invocation.json',proof/'ProcessExit.json',proof/'ClassMatrix-NativeEvidence.json',journal,log)]}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('proof',nargs='?',type=Path,default=ROOT/'ReviewArtifacts/SinglePlayer-20261225/Journal118Regression02')
    a=p.parse_args();proof=a.proof.resolve(strict=True);output=proof/'Verification.json'
    need(not output.exists(),'Immutable verification already exists')
    try:result=verify(proof)
    except Exception as error:result={'schema':1,'passed':False,'complete':False,'error':str(error),'campaign_progress_claimed':False}
    result['verifiedUtc']=dt.datetime.now(dt.timezone.utc).isoformat()
    if result['passed']:
        raw=Path(read(proof/'Invocation.json')['log']).read_bytes()
        destination=proof/'Native.log.gz'
        with destination.open('xb') as stream:stream.write(gzip.compress(raw,mtime=0))
        result['compressed_log_sha256']=sha(destination)
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({k:v for k,v in result.items() if k not in ('journal','files')},indent=2))
    return 0 if result['passed'] else 1

if __name__=='__main__':sys.exit(main())
