"""Fresh Unreal Editor process only: read-only seven-track PCM verification, no imports/saves/playback."""
import os,json,hashlib
from pathlib import Path
import unreal
PROJECT=Path(unreal.Paths.project_dir()).resolve()
MANIFEST=Path(os.environ.get('AA_ORIGINAL_MUSIC_MANIFEST',str(PROJECT/'Saved/AgentWork/OriginalMusic/Manifest.json')))
IMPORT_REPORT=Path(os.environ.get('AA_ORIGINAL_MUSIC_IMPORT_REPORT',str(PROJECT/'Saved/AgentWork/OriginalMusicImport/Report.json')))
OUT=Path(os.environ.get('AA_ORIGINAL_MUSIC_RELOAD_OUT',str(PROJECT/'Saved/AgentWork/OriginalMusicReload')));OUT.mkdir(parents=True,exist_ok=True)
def sha(p):return hashlib.sha1(Path(p).read_bytes()).hexdigest().upper()
def run():
 m=json.loads(MANIFEST.read_text());imported=json.loads(IMPORT_REPORT.read_text());assert imported['passed'],'Import did not pass'
 rows=[r for r in m['tracks'] if r['native_import_planned']];assert len(rows)==7
 saved={r['track']:r for r in imported['tracks']};assert len(saved)==7
 protected=dict(m['prior_catalog_assets']);protected.update({p:h for p,h in m['prior_music_asset_sha1'].items() if Path(p).stem=='L1'})
 assert imported['protected_assets_unchanged']==protected,'Protected baseline differs from successful import'
 allfiles={str(PROJECT/r['prior_native_asset']):saved[r['track']]['saved_asset_sha1'] for r in rows};allfiles.update({str(PROJECT/p):h for p,h in protected.items()})
 for path,h in allfiles.items():assert sha(path)==h,'Saved or protected asset changed before fresh reload: '+path
 world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world();assert world is not None
 results=[]
 for r in rows:
  source=(PROJECT/r['source']).resolve();assert sha(source)==r['source_pcm_sha1'],'Original source changed'
  name='/Game/WadInterface/Music/'+r['track'];asset=unreal.load_asset(name);assert isinstance(asset,unreal.SoundWave)
  expected=saved[r['track']];assert asset.get_path_name()==expected['asset']
  proof=OUT/(r['track']+'-stored-pcm.json')
  if proof.exists():proof.unlink()
  unreal.SystemLibrary.execute_console_command(world,f'AA.VerifyOriginalMusicPCM "{asset.get_path_name()}" "{source}" "{proof}"')
  assert proof.exists(),'Missing fresh native proof: '+r['track'];check=json.loads(proof.read_text())
  assert check['passed'] and check['stored_pcm_byte_exact'] and check['get_imported_data_byte_exact'],check
  assert check['asset']==asset.get_path_name()
  assert check['original_pcm_sha1']==check['stored_pcm_sha1']==check['get_imported_pcm_sha1']==r['source_pcm_sha1']
  assert abs(check['duration_seconds']-r['duration_seconds'])<1/22050
  assert asset.get_editor_property('looping') is True
  assert asset.get_editor_property('sound_asset_compression_type')==unreal.SoundAssetCompressionType.PCM
  results.append({'track':r['track'],'asset':asset.get_path_name(),'saved_asset_sha1':sha(PROJECT/r['prior_native_asset']),'source_pcm_sha1':r['source_pcm_sha1'],'native_proof':str(proof),'stored_pcm_byte_exact':True,'get_imported_data_byte_exact':True,'looping':True,'compression':'PCM'})
 for path,h in allfiles.items():assert sha(path)==h,'Read-only reload changed asset: '+path
 report={'passed':True,'scope':'Fresh-process source RawData and GetImportedSoundWaveData exact reload; no reimport/save/playback, no export conversion; protected current ClassicHud32 and L1 package hashes unchanged. Runtime cooked audio output is a separate proof.','tracks':results,'protected_assets_unchanged':protected,'fresh_process_required_by_launcher':True}
 (OUT/'Report.json').write_text(json.dumps(report,indent=2)+'\n');unreal.log('Fresh original PCM reload passed seven tracks; protected catalog/L1 unchanged.')
try:run()
except Exception as e:
 (OUT/'Report.json').write_text(json.dumps({'passed':False,'error':str(e)},indent=2)+'\n');raise
