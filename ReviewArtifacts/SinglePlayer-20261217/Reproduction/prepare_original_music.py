"""Audit supplied original runtime PCM and optionally wrap it losslessly as WAV. No playback."""
from pathlib import Path
import argparse,array,hashlib,json,math,struct,wave,sys
TRACKS=[f'MUSIC{i}' for i in range(1,7)]+['TITLE']
def sha(b):return hashlib.sha1(b).hexdigest().upper()
def file_sha(p):return sha(p.read_bytes()) if p.exists() else None
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--root',default='.');ap.add_argument('--out',default='Saved/AgentWork/OriginalMusic');ap.add_argument('--convert',action='store_true');args=ap.parse_args();project=Path(args.root).resolve();out=(project/args.out).resolve();out.mkdir(parents=True,exist_ok=True)
 source=project/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor';rows=[]
 for name in TRACKS+['DANCE','EGG']:
  p=source/'Exe/AAMUSIC'/(name+'.MUS');raw=p.read_bytes();assert len(raw)>0 and len(raw)%2==0
  samples=array.array('h');samples.frombytes(raw)
  if sys.byteorder!='little':samples.byteswap()
  peak=max(abs(v) for v in samples);rms=math.sqrt(sum(v*v for v in samples)/len(samples))
  row={'track':name,'native_import_planned':name in TRACKS,'source':str(p.relative_to(project)),'source_pcm_sha1':sha(raw),'source_bytes':len(raw),'format':'signed little-endian 16-bit PCM, mono, 22050 Hz; SOUND.C1015-1019','frames':len(samples),'duration_seconds':len(samples)/22050,'peak':peak,'rms':rms,'clipped_sample_count':sum(v in {-32768,32767} for v in samples)}
  wav=out/(name+'.wav');row['wav']=str(wav)
  if args.convert and name in TRACKS:
   with wave.open(str(wav),'wb') as w:w.setnchannels(1);w.setsampwidth(2);w.setframerate(22050);w.writeframes(raw)
   with wave.open(str(wav),'rb') as w:
    assert (w.getnchannels(),w.getsampwidth(),w.getframerate(),w.getnframes())==(1,2,22050,len(samples));decoded=w.readframes(w.getnframes());assert decoded==raw
   row['wrapped_wav_sha1']=file_sha(wav);row['wrapped_payload_sha1']=sha(decoded);row['lossless_payload_verified']=True
  old=project/'Content/WadInterface/Music'/(name+'.uasset');row['prior_native_asset']=str(old.relative_to(project));row['prior_native_asset_sha1']=file_sha(old)
  rows.append(row)
 infos=[]
 for p in sorted((source/'Exe').glob('L*.I')):
  words=p.read_text().split()
  if words:infos.append({'map':p.stem.upper(),'track':Path(words[0]).stem.upper(),'source':str(p.relative_to(project)),'source_sha1':file_sha(p)})
 banks=[]
 for name in ['MELODIC','DRUM']:
  p=source/'Exe'/(name+'.BNK');b=p.read_bytes();assert b[2:8]==b'ADLIB-';no,do=struct.unpack_from('<II',b,12);names=[]
  for i in range((do-no)//12):
   idx,pitch=struct.unpack_from('<HB',b,no+i*12);label=b[no+i*12+3:no+(i+1)*12].split(b'\0')[0].decode('ascii');
   if label!='Blank':names.append({'slot':i,'record':idx,'pitch_or_name_flag':pitch,'name':label})
  banks.append({'source':str(p.relative_to(project)),'sha1':sha(b),'bytes':len(b),'actual_name_slots':(do-no)//12,'nonblank_slots':names,'note':'Current existing WAVs used libADLMIDI embedded bank2, not these byte-specific banks. Supplied runtime PCM avoids a new OPL timbre guess for six map tracks and TITLE.'})
 title=(source/'Exe/TITLE.HMI').read_bytes();myne=source/'Resources/ArtFinal/MUSIC/MYNE2.HMI'
 prior={str(p.relative_to(project)):file_sha(p) for p in (project/'Content/WadInterface/Music').glob('*') if p.is_file()}
 hud=project/'Content/WadInterface/ClassicHud.uasset'
 # Locate the real catalog spelling without writing or importing anything.
 hud_candidates=list((project/'Content/WadInterface').glob('**/*ClassicHud*.uasset'))
 report={'scope':'Read-only source/music audit with optional WAV framing only; no normalization, resampling, synthesis, playback, native process or Content changes.','tracks':rows,'map_assignments':infos,'banks':banks,'title_hmi_sha1':sha(title),'title_hmi_matches_artfinal_myne2':myne.read_bytes()==title,'prior_music_asset_sha1':prior,'prior_catalog_assets':{str(p.relative_to(project)):file_sha(p) for p in hud_candidates},'unresolved':{'L1':'L61 .I requests L1. Original L1.HMI exists (13125 bytes), but no supplied L1.MUS/raw runtime PCM located. Preserve current L1 asset and label its bank2 synthesis approximation separately.'},'town_frontend_source_policy':'UPDATE.C168 starts TITLE at client init; MAP.C156 stops old music and298 starts authored L*.I cue; no TownUI/MapUnload replacement cue. Proposed native fresh Town TITLE / existing Town cue retention is a separate code patch.','converted':args.convert}
 (out/'Manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({'out':str(out),'converted':args.convert,'tracks':[{k:r[k] for k in ['track','source_bytes','duration_seconds']} for r in rows]},indent=2))
if __name__=='__main__':main()
