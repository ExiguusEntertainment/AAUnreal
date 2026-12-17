"""Independent bounded HMI event/bank audit. No synthesis, playback or imports."""
import argparse,hashlib,json,struct,collections
from pathlib import Path
ap=argparse.ArgumentParser();ap.add_argument('--hmi',required=True);ap.add_argument('--banks',default='Saved/AgentWork/L1-original-bank-candidate02.json');ap.add_argument('--output',required=True);a=ap.parse_args()
b=Path(a.hmi).read_bytes();assert b.startswith(b'HMI-MIDISONG061595')
banks=json.loads(Path(a.banks).read_text())['banks'];starts=[];offset=0
while True:
 offset=b.find(b'HMI-MIDITRACK',offset)
 if offset<0:break
 starts.append(offset);offset+=1
assert len(starts)==13
all_events=[];tracks=[]
for track,start in enumerate(starts):
 end=starts[track+1] if track+1<len(starts) else len(b);relative=struct.unpack_from('<I',b,start+0x57)[0];pos=start+relative;assert start+0x63<=pos<end
 running=0;tick=0;events=[]
 def byte():
  global pos
  if pos>=end:raise ValueError(('track overrun',track,pos,end))
  v=b[pos];pos+=1;return v
 def vlq():
  v=0
  for _ in range(5):
   q=byte();v=(v<<7)|(q&127)
   if not q&128:return v
  raise ValueError('unbounded VLQ')
 while pos<end:
  tick+=vlq();status=byte()
  if status<128:pos-=1;status=running;assert 0x80<=status<0xf0
  elif status<0xf0:running=status
  op=status>>4;channel=status&15
  if op in (8,9,10,11,14):data=[byte(),byte()];assert all(x<128 for x in data)
  elif op in (12,13):data=[byte()];assert data[0]<128
  elif status==0xff:
   kind=byte();length=vlq();data=[byte() for _ in range(length)]
   if kind==0x2f:break
   events.append({'tick':tick,'track':track,'meta':kind,'data':data});continue
  elif status in (0xf0,0xf7):length=vlq();data=[byte() for _ in range(length)];events.append({'tick':tick,'track':track,'sysex':status,'data':data});continue
  else:raise ValueError(('unsupported HMI special event (do not guess)',track,pos,hex(status)))
  event={'tick':tick,'track':track,'op':op,'channel':channel,'data':data}
  if op==9:event['duration_ticks']=vlq()
  events.append(event)
 all_events+=events;tracks.append({'track':track,'file_offset':start,'event_data_offset':relative,'events':len(events),'authored_note_ons':sum(e.get('op')==9 and e['data'][1]>0 for e in events)})
program=[0]*16;bankmsb=[0]*16;banklsb=[0]*16;notes=[];programs=[]
for e in sorted(all_events,key=lambda e:(e['tick'],e['track'])):
 ch=e.get('channel',0);op=e.get('op')
 if op==12:program[ch]=e['data'][0];programs.append(e)
 elif op==11:
  if e['data'][0]==0:bankmsb[ch]=e['data'][1]
  if e['data'][0]==32:banklsb[ch]=e['data'][1]
 elif op==9 and e['data'][1]>0:
  perc=ch==9;slot=e['data'][0] if perc else program[ch];row=banks[int(perc)]['rows'][slot]
  notes.append(dict(e,program=program[ch],percussive=perc,source_bank_slot=slot,source_bank_name=row['name'],source_bank_msb=bankmsb[ch],source_bank_lsb=banklsb[ch],source_record_sha1=row['raw_sha1'],blank=row['name'].lower()=='blank',within_declared_bank=row['within_declared_used'],expected_note_hook_instrument=slot))
counts=collections.Counter((n['percussive'],n['source_bank_slot'],n['source_bank_name']) for n in notes)
assert notes and all(n['source_bank_msb']==0 and n['source_bank_lsb']==0 for n in notes),'Unexpected nonzero MIDI bank routing'
report={'passed':True,'scope':'Independent original HMI byte parser; source program/drum routing, no synthesis or listening claim','hmi_sha1':hashlib.sha1(b).hexdigest(),'tracks':tracks,'program_changes':programs,'note_ons':len(notes),'notes':notes,'source_instrument_usage':[{'percussive':k[0],'slot':k[1],'name':k[2],'notes':v} for k,v in sorted(counts.items())],'slot127_used':any(n['source_bank_slot']==127 for n in notes),'all_notes_within_declared_bank':all(n['within_declared_bank'] for n in notes),'blank_note_count':sum(n['blank'] for n in notes),'nonblank_note_count':sum(not n['blank'] for n in notes),'no_nonzero_bank_select':True}
Path(a.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ['note_ons','slot127_used','all_notes_within_declared_bank','blank_note_count','nonblank_note_count','source_instrument_usage']},indent=2))
