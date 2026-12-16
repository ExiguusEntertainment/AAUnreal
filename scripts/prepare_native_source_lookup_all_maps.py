"""Cook original lookup bytes on canonical maps, preserving legacy lighting.

First Editor process runs this script normally. A DIFFERENT process runs it
with -AASourceLookupVerifyOnly. Neither phase enables source feedback. Native
AA.PrepareNativeWadSourceLookup performs source validation before copying only
the lookup array; the Python layer proves all protected state and other assets.
"""
from pathlib import Path
import hashlib
import importlib.util
import json
import os
import unreal


def require(value, message):
    if not value:
        raise RuntimeError(message)


def digest(path):
    result = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(block)
    return result.hexdigest()


root = Path(unreal.Paths.project_dir()).resolve()
content = root / 'Content'
exe = root / 'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe'
verify = '-AASourceLookupVerifyOnly' in unreal.SystemLibrary.get_command_line()
target = root / 'Saved/ReviewArtifacts/SourceLookupCanonical.json'
previous = json.loads(target.read_text()) if verify else None


def helper(name, file):
    spec = importlib.util.spec_from_file_location(name, root / 'Scripts' / file)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


reference = helper('lookup_reference', 'source_native_lighting_reference.py')
geometry = helper('lookup_geometry', 'refresh_native_missing_materials.py')
names = reference.campaign(exe)
allowed = {f'Maps/{name}.umap' for name in names}
all_hashes = lambda: {p.relative_to(content).as_posix(): digest(p) for p in content.rglob('*') if p.is_file()}
before_hashes = all_hashes()
report = {'process_id': os.getpid(), 'maps': {}, 'passed': False,
          'scope': 'Original lookup payload only; canonical source feedback stays disabled'}
actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def snapshot(actors):
    rows = {}
    for actor in actors:
        p, r, s = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
        rows[actor.get_name()] = {'transform': [p.x, p.y, p.z, r.pitch, r.yaw, r.roll, s.x, s.y, s.z],
            'components': geometry.snapshot(actor), 'tags': sorted(str(t) for t in actor.get_editor_property('tags')),
            'cpd': {c.get_name(): json.loads(unreal.NativeWadArtEditor.describe_primitive_data(c))
                    for c in actor.get_components_by_class(unreal.PrimitiveComponent)}}
    return json.loads(json.dumps(rows))


if verify:
    require(previous.get('passed') and previous['process_id'] != os.getpid(), 'Need successful preparation in a DIFFERENT Editor process')
    require(set(previous['maps']) == set(names), 'Campaign verification scope differs')
    require(before_hashes == previous['saved_content_hashes'], 'Saved content changed between processes')

for name in names:
    package = f'/Game/Maps/{name}'
    require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None, f'{name}: map is missing')
    require(not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), f'{name}: refuse pre-existing unsaved map changes')
    actors = actor_api.get_all_level_actors()
    levels = [actor for actor in actors if isinstance(actor, unreal.NativeWadLevel)]
    require(len(levels) == 1, f'{name}: expected one native level')
    level = levels[0]
    require(not level.is_source_light_feedback_enabled(), f'{name}: legacy mode required')
    protected = snapshot(actors)
    original = exe / f'{name}.MAP'
    source = original.read_bytes()
    sha1 = hashlib.sha1(source).hexdigest()
    require(level.get_source_lighting_metadata().source_map_sha1.lower() == sha1, f'{name}: source metadata digest mismatch')
    if verify:
        require(protected == previous['maps'][name]['protected_state'], f'{name}: protected disk state changed')
        require(bytes(level.get_cooked_source_lighting_lookup_bytes()) == source, f'{name}: original payload did not survive disk reload')
        continue
    raw = root / f'Saved/ReviewArtifacts/SourceLookupCanonical-{name}.json'
    raw.unlink(missing_ok=True)
    unreal.SystemLibrary.execute_console_command(None, f'AA.PrepareNativeWadSourceLookup {package} "{original}" "{raw}"')
    require(raw.exists(), f'{name}: native preparation did not emit a fresh report')
    native = json.loads(raw.read_text(encoding='utf-8-sig'))
    require(native.get('passed') is True and native.get('map') == package and native.get('source_feedback_enabled') is False,
            f'{name}: native preparation failed or changed source mode')
    require(native.get('source_sha1', '').lower() == sha1 and native.get('lookup_bytes') == len(source), f'{name}: native source payload proof mismatch')
    require(not level.is_source_light_feedback_enabled() and snapshot(actors) == protected, f'{name}: protected world state changed')
    require(bytes(level.get_cooked_source_lighting_lookup_bytes()) == source, f'{name}: copied payload differs from original')
    report['maps'][name] = {'protected_state': protected, 'native': native}

after_hashes = all_hashes()
if verify:
    require(after_hashes == before_hashes, 'Read-only fresh-process verification wrote content')
    verification = {'passed': True, 'process_id': os.getpid(), 'prepared_process_id': previous['process_id'], 'maps': names}
    target.with_name('SourceLookupCanonical-reload.json').write_text(json.dumps(verification, indent=2))
else:
    changed = {key for key in before_hashes.keys() | after_hashes.keys() if before_hashes.get(key) != after_hashes.get(key)}
    require(changed <= allowed, f'Unexpected asset changes (including material, mesh or texture): {sorted(changed - allowed)}')
    report.update(passed=True, changed_maps=sorted(changed), saved_content_hashes=after_hashes)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(report, indent=2))
unreal.log('Original lookup payload preservation passed; campaign lighting defaults remain legacy')
