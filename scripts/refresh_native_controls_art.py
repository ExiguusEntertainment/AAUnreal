"""Bounded original Controls art migration; repeat with -AAControlsArtVerifyOnly."""
import hashlib,json,os
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_dir()).resolve()
verify='-AAControlsArtVerifyOnly' in unreal.SystemLibrary.get_command_line()
destination=root/'Saved/ReviewArtifacts/ControlsArt.json'
destination.parent.mkdir(parents=True,exist_ok=True)
def require(value,message):
    if not value: raise RuntimeError(message)
def hashes():
    return {p.relative_to(root/'Content').as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (root/'Content').rglob('*') if p.is_file()}
prior=json.loads(destination.read_text()) if verify else None
before=hashes()
if verify:
    require(prior['passed'] and prior['process_id']!=os.getpid(),'A successful different-process preparation is required')
    require(before==prior['content_hashes'],'Content changed before fresh Controls verification')
raw=destination.with_name('ControlsArt-native-reload.json' if verify else 'ControlsArt-native.json')
unreal.SystemLibrary.execute_console_command(None,f'AA.RefreshWadControlsArt "{raw}"'+('' if verify else ' Apply'))
require(raw.exists(),'Native Controls art report missing')
native=json.loads(raw.read_text(encoding='utf-8-sig'))
require(native['passed'] and native['noncontrol_fields_exact'],'Native Controls art preservation failed')
require(len(native['controls'])==3,'Expected two original button pictures and FontNormal')
after=hashes()
if verify:
    require(before==after,'Fresh Controls verification changed Content')
    require(not any(r['new_texture'] or r['catalog_binding_added'] for r in native['controls']),'Saved Controls art did not survive a new process')
else:
    allowed={'WadInterface/Graphics/ClassicHud.uasset'}
    for row in native['controls']:
        if row['new_texture']:
            package=row['texture'].split('.')[0]
            require(package.startswith('/Game/WadInterface/'),'Unexpected original Controls destination')
            allowed.add(package.removeprefix('/Game/')+'.uasset')
    changed={p for p in before.keys()|after.keys() if before.get(p)!=after.get(p)}
    require(changed<=allowed,'Unrelated Content changed: '+str(sorted(changed-allowed)))
result=dict(passed=True,process_id=os.getpid(),native=native,content_hashes=after)
(destination.with_name('ControlsArt-reload.json') if verify else destination).write_text(json.dumps(result,indent=2)+'\n')
unreal.log('Bounded original Controls art and catalog preservation passed; fresh='+str(verify))
