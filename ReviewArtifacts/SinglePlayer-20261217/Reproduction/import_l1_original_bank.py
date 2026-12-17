"""Central Unreal commandlet only. Exactly one L1 import; all evidence required before save."""
import hashlib,json,os
from pathlib import Path
import unreal
P=Path(unreal.Paths.project_dir()).resolve();O=P/'Saved/AgentWork/L1OriginalBankImport';M=Path(os.environ.get('AA_L1_MANIFEST',str(O/'Manifest.json')))
def sha(p):return hashlib.sha1(Path(p).read_bytes()).hexdigest().upper()
def run():
 m=json.loads(M.read_text());assert m['passed'];assert sha(m['candidate_report'])==m['candidate_report_sha1'];assert sha(m['wav'])==m['wav_sha1']
 for path,h in m['source_inputs_sha1'].items():assert sha(P/path)==h
 for path,h in m['protected_assets'].items():assert sha(P/path)==h.upper()
 assert sha(P/m['prior_native_asset'])==m['prior_native_asset_sha1'];assert sha(m['prior_backup'])==m['prior_native_asset_sha1']
 asset=unreal.load_asset('/Game/WadInterface/Music/L1');assert isinstance(asset,unreal.SoundWave)
 fields=['volume','pitch','sound_group','virtualization_mode','loading_behavior','compression_quality','sound_class_object'];before={f:asset.get_editor_property(f) for f in fields}
 before_report={f:(v.get_path_name() if isinstance(v,unreal.Object) else str(v)) for f,v in before.items()}
 # Avoid factory decoding old BINKA before replacing its source. Intended new codec is PCM.
 asset.set_editor_property('sound_asset_compression_type',unreal.SoundAssetCompressionType.PCM)
 task=unreal.AssetImportTask();task.filename=m['wav'];task.destination_path='/Game/WadInterface/Music';task.destination_name='L1';task.automated=True;task.replace_existing=True;task.save=False
 unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task]);objects=task.get_objects();assert len(objects)==1 and isinstance(objects[0],unreal.SoundWave);asset=objects[0]
 for f,v in before.items():asset.set_editor_property(f,v)
 asset.set_editor_property('looping',True);asset.set_editor_property('sound_asset_compression_type',unreal.SoundAssetCompressionType.PCM)
 proof=O/'L1-stored-pcm.json'
 if proof.exists():proof.unlink()
 world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world();assert world is not None
 unreal.SystemLibrary.execute_console_command(world,f'AA.VerifyRenderedMusicPCM "{asset.get_path_name()}" "{m["wav"]}" "{proof}"')
 assert proof.exists();v=json.loads(proof.read_text());assert v['passed'] and v['stored_pcm_byte_exact'] and v['get_imported_data_byte_exact'];assert v['original_pcm_sha1']==v['stored_pcm_sha1']==v['get_imported_pcm_sha1']==m['pcm_sha1'];assert v['channels']==2 and v['rate']==44100 and v['frames']==m['frames']
 assert all(asset.get_editor_property(f)==value for f,value in before.items())
 for path,h in m['protected_assets'].items():assert sha(P/path)==h.upper()
 assert unreal.EditorAssetLibrary.save_loaded_asset(asset,only_if_is_dirty=False)
 for path,h in m['protected_assets'].items():assert sha(P/path)==h.upper()
 r={'passed':True,'scope':m['scope'],'asset':asset.get_path_name(),'manifest_sha1':sha(M),'prior_asset_sha1':m['prior_native_asset_sha1'],'saved_asset_sha1':sha(P/m['prior_native_asset']),'pcm_sha1':m['pcm_sha1'],'native_proof':str(proof),'protected_settings':before_report,'protected_settings_retained':True,'protected_assets_unchanged':m['protected_assets']}
 (O/'Report.json').write_text(json.dumps(r,indent=2)+'\n');unreal.log('L1 source-bank reinterpretation saved after exact PCM proof; original7/catalog protected.')
try:run()
except Exception as e:(O/'Report.json').write_text(json.dumps({'passed':False,'error':str(e)},indent=2)+'\n');raise
