"""Run ONLY in Unreal Editor commandlet, centrally. Imports seven verified original PCM WAVs, no playback."""
import os,json,hashlib,wave
from pathlib import Path
import unreal
PROJECT=Path(unreal.Paths.project_dir()).resolve()
MANIFEST=Path(os.environ.get('AA_ORIGINAL_MUSIC_MANIFEST',str(PROJECT/'Saved/AgentWork/OriginalMusic/Manifest.json')))
OUT=PROJECT/'Saved/AgentWork/OriginalMusicImport';OUT.mkdir(parents=True,exist_ok=True)
def sha(p):return hashlib.sha1(Path(p).read_bytes()).hexdigest().upper()
def payload(p):
 with wave.open(str(p),'rb') as w:return w.getparams(),w.readframes(w.getnframes())
def run():
 m=json.loads(MANIFEST.read_text());rows=[r for r in m['tracks'] if r['native_import_planned']];assert len(rows)==7 and m['converted']
 # Complete all fallible identity checks BEFORE importing any package.
 for r in rows:
  p=Path(r['wav']);fmt,raw=payload(p)
  assert (fmt.nchannels,fmt.sampwidth,fmt.framerate,fmt.nframes)==(1,2,22050,r['frames'])
  assert hashlib.sha1(raw).hexdigest().upper()==r['source_pcm_sha1'] and sha(p)==r['wrapped_wav_sha1']
  old=PROJECT/r['prior_native_asset'];assert (sha(old) if old.exists() else None)==r['prior_native_asset_sha1'],f'Artist/current asset changed since audit: {old}'
 protected=dict(m['prior_catalog_assets']);protected.update({p:h for p,h in m['prior_music_asset_sha1'].items() if Path(p).stem=='L1'})
 for path,h in protected.items():assert sha(PROJECT/path)==h
 settings={};tasks=[];fields=['volume','pitch','sound_group','virtualization_mode','loading_behavior','compression_quality','sound_class_object']
 for r in rows:
  path='/Game/WadInterface/Music/'+r['track'];existing=unreal.load_asset(path)
  if existing:
   assert isinstance(existing,unreal.SoundWave)
   settings[r['track']]={f:existing.get_editor_property(f) for f in fields}
   # SoundFactory eagerly initializes the OLD runtime codec before replacement; intended migration codec is already PCM.
   existing.set_editor_property('sound_asset_compression_type',unreal.SoundAssetCompressionType.PCM)
  t=unreal.AssetImportTask();t.filename=r['wav'];t.destination_path='/Game/WadInterface/Music';t.destination_name=r['track'];t.automated=True;t.replace_existing=True;t.save=False;tasks.append(t)
 unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
 results=[];verified=[]
 world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
 assert world is not None,'Editor world is required for the read-only verification console command'
 for r,t in zip(rows,tasks):
  objects=t.get_objects();assert len(objects)==1 and isinstance(objects[0],unreal.SoundWave),r['track'];asset=objects[0]
  for f,value in settings.get(r['track'],{}).items():asset.set_editor_property(f,value)
  asset.set_editor_property('looping',True)
  asset.set_editor_property('sound_asset_compression_type',unreal.SoundAssetCompressionType.PCM)
  proof=OUT/(r['track']+'-stored-pcm.json')
  if proof.exists():proof.unlink()
  source=(PROJECT/r['source']).resolve()
  command=f'AA.VerifyOriginalMusicPCM "{asset.get_path_name()}" "{source}" "{proof}"'
  unreal.SystemLibrary.execute_console_command(world,command)
  assert proof.exists(),'Native verifier did not write a fresh report: '+r['track']
  check=json.loads(proof.read_text())
  assert check['passed'] and check['stored_pcm_byte_exact'] and check['get_imported_data_byte_exact'],check
  assert check['asset']==asset.get_path_name() and check['original_pcm_sha1']==r['source_pcm_sha1'] and check['stored_pcm_sha1']==r['source_pcm_sha1']
  assert all(asset.get_editor_property(f)==v for f,v in settings.get(r['track'],{}).items()),'Protected SoundWave setting changed'
  results.append({'track':r['track'],'asset':asset.get_path_name(),'original_pcm_sha1':r['source_pcm_sha1'],'stored_pcm_sha1':check['stored_pcm_sha1'],'get_imported_pcm_sha1':check['get_imported_pcm_sha1'],'duration_seconds':check['duration_seconds'],'looping':asset.get_editor_property('looping'),'compression':str(asset.get_editor_property('sound_asset_compression_type')),'protected_settings_retained':True,'native_proof':str(proof)})
  verified.append((r,asset))
 # All seven in-memory payloads must pass before the first intended asset save.
 for r,asset in verified:
  assert unreal.EditorAssetLibrary.save_loaded_asset(asset,only_if_is_dirty=False)
  next(x for x in results if x['track']==r['track'])['saved_asset_sha1']=sha(PROJECT/r['prior_native_asset'])
 for path,h in protected.items():assert sha(PROJECT/path)==h,'Protected L1/catalog asset changed: '+path
 report={'passed':True,'scope':'Seven original supplied runtime PCM tracks only; imported source payload verified byte-exact through stored RawData and GetImportedSoundWaveData; exporter float/cue round trip excluded; no normalization/resampling/synthesis/playback, no catalog/map/HUD or L1 save. Explicit PCM codec for runtime cook. Native playback/mix/loop/restart requires separate central checks.','tracks':results,'protected_assets_unchanged':protected,'retained_l1_synthesis_limit':m['unresolved']['L1']}
 (OUT/'Report.json').write_text(json.dumps(report,indent=2)+'\n');unreal.log('Original music PCM import passed seven tracks; L1/catalog protected.')
try:run()
except Exception as e:
 (OUT/'Report.json').write_text(json.dumps({'passed':False,'error':str(e)},indent=2)+'\n');raise
