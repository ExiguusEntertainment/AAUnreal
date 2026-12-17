"""Read-only PCM capture measurements. No playback, imports, or asset writes.
Usage: python analyze_muted_audio_capture.py capture.wav --output metrics.json [--trim-start .25] [--trim-end .25]
Pitch claims require a declared narrow-band diagnostic tone; source PCM metrics alone do not prove pitch.
"""
import argparse,array,hashlib,json,math,sys,wave
from pathlib import Path
ap=argparse.ArgumentParser();ap.add_argument('wav');ap.add_argument('--output',required=True);ap.add_argument('--trim-start',type=float,default=0);ap.add_argument('--trim-end',type=float,default=0);a=ap.parse_args()
p=Path(a.wav); raw=p.read_bytes()
with wave.open(str(p),'rb') as w:
 rate=w.getframerate();channels=w.getnchannels();width=w.getsampwidth();frames=w.getnframes();pcm=w.readframes(frames)
 if width!=2 or channels!=2 or w.getcomptype()!='NONE':raise SystemExit('Require uncompressed signed PCM16 stereo; do not silently reinterpret float or multichannel output.')
x=array.array('h');x.frombytes(pcm)
if sys.byteorder!='little':x.byteswap()
first=int(a.trim_start*rate);last=frames-int(a.trim_end*rate)
if first<0 or last<=first or last>frames:raise SystemExit('Invalid measurement window')
cs=[list(x[2*first+c:2*last:2]) for c in range(2)]
def measure(v):
 n=len(v);rms=math.sqrt(sum(q*q for q in v)/n)/32768;peak=max(abs(q) for q in v)/32768
 return {'rms':rms,'rms_dbfs':20*math.log10(rms) if rms else None,'peak':peak,'dc':sum(v)/(n*32768),'rail_samples':sum(q in (-32768,32767) for q in v),'zero_crossings':sum((v[i]>=0)!=(v[i-1]>=0) for i in range(1,n))}
m=[measure(v) for v in cs];energy=sum(q*q for q in cs[0])+sum(q*q for q in cs[1]);dot=sum(l*r for l,r in zip(*cs));norm=math.sqrt(sum(q*q for q in cs[0])*sum(q*q for q in cs[1]))
out={'status':'measurement_only_not_listening_acceptance','wav':str(p.resolve()),'wav_sha1':hashlib.sha1(raw).hexdigest(),'pcm_sha1':hashlib.sha1(pcm).hexdigest(),'sample_rate':rate,'channels':channels,'bits':16,'frames':frames,'duration_seconds':frames/rate,'window_first_frame':first,'window_last_frame_exclusive':last,'left':m[0],'right':m[1],'left_minus_right_rms_db':20*math.log10(m[0]['rms']/m[1]['rms']) if all(q['rms'] for q in m) else None,'stereo_correlation':dot/norm if norm else None,'nonzero':energy>0,'rail_count_is_not_automatically_clipping':True,'pitch_not_inferred_from_noisy_original_sample':True}
Path(a.output).parent.mkdir(parents=True,exist_ok=True);Path(a.output).write_text(json.dumps(out,indent=2)+'\n');print(json.dumps({'output':a.output,'frames':frames,'nonzero':energy>0}))
