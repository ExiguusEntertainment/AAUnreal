"""Fresh Unreal process, read-only L1 plus protected seven original PCM/catalog package verification."""
import hashlib,json,os
from pathlib import Path
import unreal
P=Path(unreal.Paths.project_dir()).resolve();O=P/'Saved/AgentWork/L1OriginalBankReload';O.mkdir(parents=True,exist_ok=True);M=Path(os.environ.get('AA_L1_MANIFEST',str(P/'Saved/AgentWork/L1OriginalBankImport/Manifest.json')));I=Path(os.environ.get('AA_L1_IMPORT_REPORT',str(P/'Saved/AgentWork/L1OriginalBankImport/Report.json')))
def sha(p):return hashlib.sha1(Path(p).read_bytes()).hexdigest().upper()
def run():
 m=json.loads(M.read_text());i=json.loads(I.read_text());assert m['passed'] and i['passed'] and i['manifest_sha1']==sha(M)
 assert sha(P/m['prior_native_asset'])==i['saved_asset_sha1'];assert sha(m['prior_backup'])==m['prior_native_asset_sha1'];assert sha(m['wav'])==m['wav_sha1']
 for path,h in m['source_inputs_sha1'].items():assert sha(P/path)==h
 for path,h in m['protected_assets'].items():assert sha(P/path)==h.upper()
 asset=unreal.load_asset(i['asset']);assert isinstance(asset,unreal.SoundWave)
 assert asset.get_editor_property('looping') is True and asset.get_editor_property('sound_asset_compression_type')==unreal.SoundAssetCompressionType.PCM
 for field,expected in i['protected_settings'].items():
  v=asset.get_editor_property(field);actual=v.get_path_name() if isinstance(v,unreal.Object) else str(v);assert actual==expected,field
 proof=O/'L1-stored-pcm.json'
 if proof.exists():proof.unlink()
 world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world();assert world is not None
 unreal.SystemLibrary.execute_console_command(world,f'AA.VerifyRenderedMusicPCM "{asset.get_path_name()}" "{m["wav"]}" "{proof}"')
 assert proof.exists();v=json.loads(proof.read_text());assert v['passed'] and v['stored_pcm_byte_exact'] and v['get_imported_data_byte_exact'];assert v['original_pcm_sha1']==v['stored_pcm_sha1']==v['get_imported_pcm_sha1']==m['pcm_sha1'];assert v['channels']==2 and v['rate']==44100 and v['frames']==m['frames']
 assert sha(P/m['prior_native_asset'])==i['saved_asset_sha1']
 for path,h in m['protected_assets'].items():assert sha(P/path)==h.upper()
 report={'passed':True,'scope':m['scope']+' Fresh read-only process; no import/save/export/playback.','saved_asset_sha1':i['saved_asset_sha1'],'original_asset_backup_sha1':m['prior_native_asset_sha1'],'pcm_sha1':m['pcm_sha1'],'native_proof':str(proof),'protected_settings_retained':True,'protected_assets_unchanged':m['protected_assets']}
 (O/'Report.json').write_text(json.dumps(report,indent=2)+'\n');unreal.log('L1 fresh PCM reload passed, original seven/catalog protected unchanged.')
try:run()
except Exception as e:(O/'Report.json').write_text(json.dumps({'passed':False,'error':str(e)},indent=2)+'\n');raise
