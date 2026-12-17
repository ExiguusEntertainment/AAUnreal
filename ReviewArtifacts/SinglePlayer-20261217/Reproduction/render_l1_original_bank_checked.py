"""Saved-only source-bank experiment. No hardware playback or Unreal imports.
Default audits BNK only. --render explicitly enables offline DLL PCM synthesis.
Runtime render and auditory comparison are PENDING; do not replace L1 asset based on this script alone.
Mapping reference: https://github.com/Wohlstand/libADLMIDI/blob/master/utils/gen_adldata/file_formats/load_bnk.h
"""
import argparse,ctypes as C,hashlib,json,os,struct,wave
from pathlib import Path
ap=argparse.ArgumentParser();ap.add_argument('--melodic',required=True);ap.add_argument('--drum',required=True);ap.add_argument('--hmi');ap.add_argument('--dll');ap.add_argument('--output',required=True);ap.add_argument('--render',action='store_true');a=ap.parse_args()
def sha(p):return hashlib.sha1(Path(p).read_bytes()).hexdigest()
def bank(path,drum):
 b=Path(path).read_bytes();assert b[2:8]==b'ADLIB-';used,total,no,do=struct.unpack_from('<HHII',b,8)
 physical=(do-no)//12;assert physical==128 and do+physical*30==len(b)
 rows=[]
 for n in range(physical):
  idx,pitch,name=struct.unpack_from('<HB9s',b,no+n*12);r=b[do+idx*30:do+(idx+1)*30];assert len(r)==30
  def op(q,w):return [(q[9]<<7)|(q[10]<<6)|(q[5]<<5)|(q[11]<<4)|q[1],(q[0]<<6)|q[8],(q[3]<<4)|q[6],(q[4]<<4)|q[7],w]
  rows.append({'slot':n,'name':name.split(b'\0')[0].decode('ascii'),'within_declared_used':n<used,'percussion_key':pitch if drum else 0,'mode':r[0],'voice':r[1],'feedback_connection':(r[4]<<1)|r[14],'operators':[op(r[2:15],r[28]),op(r[15:28],r[29])],'raw_sha1':hashlib.sha1(r).hexdigest()})
 return {'path':str(Path(path).resolve()),'sha1':sha(path),'used':used,'total':total,'physical_slots':physical,'rows':rows}
banks=[bank(a.melodic,False),bank(a.drum,True)];out=Path(a.output);out.parent.mkdir(parents=True,exist_ok=True)
report={'status':'source_bank_audit_only','mapping_reference':'https://github.com/Wohlstand/libADLMIDI/blob/master/utils/gen_adldata/file_formats/load_bnk.h','banks':banks,'rendered':False,'not_exact_original_sos_driver_emulation':True,'slot127_policy':'preserved physical slot, header declares127; original SOS semantics need independent note/program trace'}
if a.render:
 if not a.dll or not a.hmi:raise SystemExit('--render requires --dll and --hmi')
 dllpath=Path(a.dll).resolve();cookie=os.add_dll_directory(str(dllpath.parent));d=C.CDLL(str(dllpath))
 class Bank(C.Structure):_fields_=[('pointer',C.c_void_p*3)]
 class Id(C.Structure):_fields_=[('percussive',C.c_uint8),('msb',C.c_uint8),('lsb',C.c_uint8)]
 class Op(C.Structure):_fields_=[(x,C.c_uint8) for x in ['avekf_20','ksl_l_40','atdec_60','susrel_80','waveform_E0']]
 class Ins(C.Structure):_fields_=[('version',C.c_int),('note_offset1',C.c_int16),('note_offset2',C.c_int16),('midi_velocity_offset',C.c_int8),('second_voice_detune',C.c_int8),('percussion_key_number',C.c_uint8),('inst_flags',C.c_uint8),('fb_conn1_C0',C.c_uint8),('fb_conn2_C0',C.c_uint8),('operators',Op*4),('delay_on_ms',C.c_uint16),('delay_off_ms',C.c_uint16)]
 def fn(name,res,args):f=getattr(d,name);f.restype=res;f.argtypes=args;return f
 init=fn('adl_init',C.c_void_p,[C.c_long]);close=fn('adl_close',None,[C.c_void_p]);dev=init(44100)
 if not dev:raise SystemExit('adl_init failed')
 try:
  getbank=fn('adl_getBank',C.c_int,[C.c_void_p,C.POINTER(Id),C.c_int,C.POINTER(Bank)]);setins=fn('adl_setInstrument',C.c_int,[C.c_void_p,C.POINTER(Bank),C.c_uint,C.POINTER(Ins)]);getins=fn('adl_getInstrument',C.c_int,[C.c_void_p,C.POINTER(Bank),C.c_uint,C.POINTER(Ins)]);readback=0
  for perc,source in enumerate(banks):
   handle=Bank();ident=Id(perc,0,0);assert getbank(dev,C.byref(ident),1,C.byref(handle))==0
   for row in source['rows']:
    ins=Ins();ins.percussion_key_number=row['percussion_key'];ins.inst_flags=4 if row['name'].lower()=='blank' else 0;ins.fb_conn1_C0=row['feedback_connection'];ins.delay_on_ms=1000;ins.delay_off_ms=300
    for i,op in enumerate(row['operators']):ins.operators[i]=Op(*op)
    assert setins(dev,C.byref(handle),row['slot'],C.byref(ins))==0
    gotins=Ins();assert getins(dev,C.byref(handle),row['slot'],C.byref(gotins))==0
    assert bytes(gotins)==bytes(ins),('Instrument readback differs',perc,row['slot'])
    readback+=1
  assert fn('adl_setNumChips',C.c_int,[C.c_void_p,C.c_int])(dev,4)==0
  fn('adl_setVolumeRangeModel',None,[C.c_void_p,C.c_int])(dev,10)
  fn('adl_setLoopEnabled',None,[C.c_void_p,C.c_int])(dev,0)
  assert fn('adl_openFile',C.c_int,[C.c_void_p,C.c_char_p])(dev,str(Path(a.hmi).resolve()).encode())==0
  events=[]
  Hook=C.CFUNCTYPE(None,C.c_void_p,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint8),C.c_size_t)
  @Hook
  def raw_hook(user,kind,subtype,channel,data,length):
   if kind in (9,12,0x90,0xc0):events.append(dict(kind=kind,subtype=subtype,channel=channel,data=list(data[:length])))
  fn('adl_setRawEventHook',None,[C.c_void_p,Hook,C.c_void_p])(dev,raw_hook,None)
  play=fn('adl_play',C.c_int,[C.c_void_p,C.c_int,C.POINTER(C.c_int16)]);atend=fn('adl_atEnd',C.c_int,[C.c_void_p]);buf=(C.c_int16*8192)();frames=0
  wav=out.with_suffix('.wav')
  with wave.open(str(wav),'wb') as w:
   w.setnchannels(2);w.setsampwidth(2);w.setframerate(44100)
   while not atend(dev):
    got=play(dev,len(buf),buf)
    if got<=0:break
    w.writeframes(C.string_at(buf,got*2));frames+=got//2
    if frames>44100*900:raise RuntimeError('Bounded900 second render exceeded')
  report.update(bank_readback_exact=readback,raw_program_note_events=events,status='offline_synthesis_pending_acceptance',rendered=True,hmi_sha1=sha(a.hmi),dll_sha1=sha(a.dll),wav=str(wav),wav_sha1=sha(wav),frames=frames,seconds=frames/44100,volume_model='HMI10',chips=4,loop=False,experimental_delays_ms=[1000,300])
 finally:close(dev);cookie.close()
out.write_text(json.dumps(report,indent=2)+'\n');print(out)
