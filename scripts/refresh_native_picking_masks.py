"""Source-only cooked opacity metadata; repeat in another process with -AAPickingMasksVerifyOnly."""
import hashlib,json,os
from pathlib import Path
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
content=root/'Content'
report_path=root/'Saved/ReviewArtifacts/PickingMaskRefresh.json'
verify='-AAPickingMasksVerifyOnly' in unreal.SystemLibrary.get_command_line()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def require(value,message):
    if not value: raise RuntimeError(message)
def hashes(): return {p.relative_to(content).as_posix():sha(p) for p in content.rglob('*') if p.is_file()}
previous=json.loads(report_path.read_text()) if verify else None
before=hashes()
if verify:
    require(previous['passed'] and previous['process_id']!=os.getpid(),'Need a successful different-process preparation')
    require(previous['content_hashes']==before,'Content changed before fresh verification')
raw=report_path.with_name('PickingMaskRefresh-native-reload.json' if verify else 'PickingMaskRefresh-native.json')
raw.unlink(missing_ok=True)
require(unreal.NativeWadArtEditor.refresh_picking_masks(str(raw),not verify),'Native source opacity refresh failed')
native=json.loads(raw.read_text(encoding='utf-8-sig'))
require(native['passed'] and native['textures']>0 and native['materials']>0 and native['material_bindings_match'] and all(r['coverage_matches'] for r in native['assets']),'Missing or mismatching source coverage/material bindings')
after=hashes()
if verify:
    require(before==after,'Read-only verification changed content')
    rows={r['texture']:{k:r[k] for k in ['source_guid','source_mip_sha1','width','height']} for r in native['assets']}
    require(rows==previous['source_inputs'],'Disk reload changed protected source pixels/GUID/dimensions')
    output=report_path.with_name('PickingMaskRefresh-reload.json')
    result=dict(passed=True,process_id=os.getpid(),preparation_process_id=previous['process_id'],textures=native['textures'])
else:
    changed={p for p in before.keys()|after.keys() if before.get(p)!=after.get(p)}
    allowed={'WadInterface/Metadata/WorldSpritePicking.uasset'}
    require(native['source_textures_never_saved'] and changed<=allowed,'Unexpected map/material/mesh/pixel-art writes: '+str(sorted(changed-allowed)))
    result=dict(passed=True,process_id=os.getpid(),textures=native['textures'],changed_assets=sorted(changed),content_hashes=after,source_inputs={r['texture']:{k:r[k] for k in ['source_guid','source_mip_sha1','width','height']} for r in native['assets']})
    output=report_path
output.parent.mkdir(parents=True,exist_ok=True)
output.write_text(json.dumps(result,indent=2)+'\n')
unreal.log('Source opacity disk/pixel preservation passed')
