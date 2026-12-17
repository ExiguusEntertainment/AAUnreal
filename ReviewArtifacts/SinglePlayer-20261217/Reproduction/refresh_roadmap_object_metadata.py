"""Bounded shared metadata-only refresh; run Apply and Verify in separate editor processes."""
import hashlib
import json
from pathlib import Path
import re
import unreal
root=Path(unreal.Paths.project_dir()).resolve()
command=unreal.SystemLibrary.get_command_line()
verify='-WadObjectMetadataVerify' in command
match=re.search(r'-WadObjectMetadataAttempt=([A-Za-z0-9_-]+)',command)
attempt=match[1] if match else '01'
proof=root/'ReviewArtifacts/SinglePlayer-20261217/ObjectMetadata'
proof.mkdir(parents=True,exist_ok=True)
output=proof/(('Verify' if verify else 'Apply')+attempt+'.json')
acceptance=proof/(('Verify' if verify else 'Apply')+attempt+'-Preservation.json')
assert not output.exists() and not acceptance.exists(),'Immutable metadata attempt already exists'
metadata='Content/WadInterface/Metadata/WorldSpriteLighting.uasset'
def digest(path):
 h=hashlib.sha256()
 with path.open('rb') as source:
  for chunk in iter(lambda:source.read(1024*1024),b''):h.update(chunk)
 return h.hexdigest()
def snapshot():return {p.relative_to(root).as_posix():digest(p) for p in sorted((root/'Content').rglob('*')) if p.is_file()}
before=snapshot()
unreal.SystemLibrary.execute_console_command(None,f'AA.RefreshWadObjectMetadata "{output.as_posix()}" '+('Verify' if verify else 'Apply'))
assert output.exists(),'Native metadata refresh did not produce a report'
report=json.loads(output.read_text(encoding='utf-8-sig'))
assert report['passed'] and report['original_attributes_unchanged'] and report['no_maps_materials_or_geometry_saved']
assert report['death_descriptor_version']==1
assert report['source_object_descriptors']==542 and report['applied'] is (not verify)
after=snapshot();assert set(before)==set(after),'Content file census changed'
changed=[p for p in before if before[p]!=after[p]]
assert not changed if verify else set(changed)<=set([metadata]),changed
assert metadata in after
acceptance.write_text(json.dumps(dict(passed=True,verify_only=verify,changed=changed,metadata_sha256=after[metadata],protected_content_sha256={p:h for p,h in after.items() if p!=metadata},native_report_sha256=digest(output),scope='All Content file identities/bytes protected except the existing shared object metadata asset. Original attributes preserved. Fresh process Verify required.'),indent=2)+'\n',encoding='utf-8')
print('Shared original object metadata '+('verified' if verify else 'refreshed')+'; protected Content unchanged.')
