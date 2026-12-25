#!/usr/bin/env python3
"""Read-only checkpoint gate and diagnostic journal summary; never launches UE or writes saves."""
import argparse,hashlib,importlib.util,json,collections
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
NAME='EarnedPaladinQ5Continuous01'
PIN='b01be704ee75410c5acd481ff4d2ce065a05d699390f918c16301b5bf1630580'
codec=ROOT/'Saved/AgentWork/verify_earned_paladin_destruction03.py'
spec=importlib.util.spec_from_file_location('earned_q5_tagged_codec',codec);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser(description=__doc__);group=p.add_mutually_exclusive_group(required=True)
    group.add_argument('--source',type=Path);group.add_argument('--town5',type=Path);group.add_argument('--evidence',type=Path)
    a=p.parse_args()
    if a.source or a.town5:
        path=a.source or a.town5;state=module.TaggedSave(path.read_bytes()).state()
        module.need(state['map']=='/Game/Maps/WadTown' and state['class']==8 and state['slot']==0 and state['name']=='Campaign Paladin'
                    and state['active_quest']==-1 and state['succeeded'] is True and state['health']>0,'Wrong actual normal Town result')
        if a.source:
            module.need(sha(path)==PIN and all(state[k]==v for k,v in {'health':4885,'mana':1488,'xp':579820,'level':7,'wallet':4346,'bank':0,'result_quest':4}.items()),'Actual Paladin09 Town4 source differs')
        else:module.need(state['result_quest']==5 and 918 not in state['object_types'],'New alias is not a normal successful Q5 return')
        print(json.dumps({'checkpointGatePassed':True,'sha256':sha(path),'state':state,'semanticAcceptanceClaimed':False}));return
    proof=a.evidence;inv=json.loads((proof/'Invocation.json').read_text(encoding='utf-8-sig'));end=json.loads((proof/'ProcessExit.json').read_text(encoding='utf-8-sig'))
    rows=[];errors=[];journal=proof/'ReviewDamage.jsonl'
    if journal.exists():
        for line_no,line in enumerate(journal.read_text(encoding='utf-8-sig').splitlines(),1):
            try:rows.append(json.loads(line))
            except json.JSONDecodeError as error:errors.append({'line':line_no,'error':str(error)})
    result={'schema':1,'recordType':'DiagnosticEvidenceInventory','scope':'Continuous earned Q5 diagnostic from actual fresh Paladin09 Town4. No route, fresh campaign or journal completeness acceptance implied.','gameplayAccepted':False,'freshCampaignClaimed':False,'sourceFailedPaladin09RemainsFailed':True,'sourceAliasSha256':PIN,'process':end,'journalPresent':journal.exists(),'journalRows':len(rows),'journalParseErrors':errors,'journalSha256':sha(journal) if journal.exists() else None,'warning':'typed_damage and encounter_health can describe stages of the same hit; never sum them. Owner unknown remains unknown. Missing journal is not success.'}
    out=proof/'DiagnosticInventory.json'
    with out.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'diagnosticInventory':str(out),'journalRows':len(rows),'gameplayAccepted':False}))
if __name__=='__main__':
    try:main()
    except (OSError,ValueError,KeyError,TypeError) as error:raise SystemExit(str(error))
