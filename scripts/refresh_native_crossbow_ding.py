"""Add only the original selected-ammo refusal sample; fresh audit flag below."""
import hashlib,json,os
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
verify='-AACrossbowDingVerifyOnly' in unreal.SystemLibrary.get_command_line()
destination=root/'Saved/ReviewArtifacts/CrossbowDing.json'
destination.parent.mkdir(parents=True,exist_ok=True)
def require(v,m):
    if not v: raise RuntimeError(m)
def hashes():
    return {p.relative_to(root/'Content').as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (root/'Content').rglob('*') if p.is_file()}
before=hashes();prior=json.loads(destination.read_text()) if verify else None
if verify:
    require(prior['passed'] and prior['process_id']!=os.getpid(),'Need a successful different-process preparation')
    require(before==prior['content_hashes'],'Content changed before fresh sound verification')
raw=destination.with_name('CrossbowDing-native-reload.json' if verify else 'CrossbowDing-native.json')
unreal.SystemLibrary.execute_console_command(None,f'AA.RefreshWadCrossbowDing "{raw}"'+('' if verify else ' Apply'))
native=json.loads(raw.read_text(encoding='utf-8-sig'))
require(native['passed'] and native['other_catalog_fields_exact'] and native['sample_present'],'Native bounded sound preservation failed')
require(native['artist_sample_preserved'] or native['actual_pcm_sha1']==native['source_pcm_sha1'],'Original refusal sample differs')
after=hashes()
if verify:
    require(before==after and not native['saved'],'Read-only fresh sound verification wrote Content')
    require(native['actual_pcm_sha1']==prior['native']['actual_pcm_sha1'],'Saved sample did not survive a new process')
else:
    changed={p for p in before.keys()|after.keys() if before.get(p)!=after.get(p)}
    require(changed<={'WadInterface/Graphics/ClassicHud.uasset'},'Unrelated Content changed')
result=dict(passed=True,process_id=os.getpid(),native=native,content_hashes=after)
(destination.with_name('CrossbowDing-reload.json') if verify else destination).write_text(json.dumps(result,indent=2)+'\n')
unreal.log('Bounded crossbow refusal original PCM and disk preservation passed; fresh='+str(verify))
