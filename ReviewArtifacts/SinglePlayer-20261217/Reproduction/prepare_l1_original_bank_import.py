"""Prepare Saved-only immutable L1 candidate/baseline; no Unreal imports or playback."""
import hashlib,json,shutil,wave
from pathlib import Path
P=Path.cwd();O=P/'Saved/AgentWork/L1OriginalBankImport';O.mkdir(parents=True,exist_ok=True)
def sha(p):return hashlib.sha1(Path(p).read_bytes()).hexdigest().upper()
C=P/'Saved/AgentWork/L1-original-bank-candidate03.json';c=json.loads(C.read_text());assert c['passed'] and c['bank_readback_exact']==256 and c['no_extra_embedded_bank'] and c['all_source_nonblank_instruments_sounded'] and c['repeat_pcm_identical'] and c['slot127_not_used']
wav=(P/c['wav']).resolve();assert sha(wav)==c['wav_sha1'].upper()
with wave.open(str(wav),'rb') as w:
 assert (w.getnchannels(),w.getsampwidth(),w.getframerate())==(2,2,44100);frames=w.getnframes();pcm=w.readframes(frames)
assert frames==c['frames'] and pcm
music=json.loads((P/'Saved/AgentWork/OriginalMusic/Manifest.json').read_text());imported=json.loads((P/'Saved/AgentWork/OriginalMusicImport/Report.json').read_text());assert imported['passed'] and len(imported['tracks'])==7
protected=dict(music['prior_catalog_assets'])
for row in imported['tracks']:
 path=next(r['prior_native_asset'] for r in music['tracks'] if r['track']==row['track']);protected[path]=row['saved_asset_sha1']
for path,h in protected.items():assert sha(P/path)==h.upper(),path
prior='Content/WadInterface/Music/L1.uasset';expected=next(h for path,h in music['prior_music_asset_sha1'].items() if Path(path).stem=='L1');assert sha(P/prior)==expected.upper()
backup=O/'Before/L1.uasset';backup.parent.mkdir(exist_ok=True);shutil.copy2(P/prior,backup);assert sha(backup)==expected.upper()
source_inputs={str(C.relative_to(P)):sha(C),'Saved/AgentWork/L1-authored-routing-audit.json':sha(P/'Saved/AgentWork/L1-authored-routing-audit.json')}
for path in [P/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal/MUSIC/L1.HMI',*[Path(b['path']) for b in c['banks']]]:source_inputs[str(path.resolve())]=sha(path)
m={'passed':True,'candidate_report':str(C),'candidate_report_sha1':sha(C),'wav':str(wav),'wav_sha1':sha(wav),'pcm_sha1':hashlib.sha1(pcm).hexdigest().upper(),'frames':frames,'duration_seconds':frames/44100,'source_inputs_sha1':source_inputs,'prior_native_asset':prior,'prior_native_asset_sha1':expected.upper(),'prior_backup':str(backup),'protected_assets':protected,'scope':'Only L1 native OPL source-bank reinterpretation. Exact supplied7 runtime PCM and refreshed32-sample ClassicHud protected. Not original SOS/device bit-parity or subjective listening acceptance.'}
(O/'Manifest.json').write_text(json.dumps(m,indent=2)+'\n');print(O/'Manifest.json')
