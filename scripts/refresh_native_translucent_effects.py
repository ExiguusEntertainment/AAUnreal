"""Bounded native half-alpha clouds and five ELMARK placements; no geometry rebuild.

First Editor runs this script. A DIFFERENT Editor uses -AAEffectTranslucencyVerifyOnly.
Calls only AA.RefreshNativeWadTranslucentEffects <MAP> <name> <package> <report>.
Original TRANSLUC.DAT destination-indexed composition remains unimplemented.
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
    value = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()


project = Path(unreal.Paths.project_dir()).resolve()
content = project / 'Content'


def helper(name, file):
    spec = importlib.util.spec_from_file_location(name, project / 'Scripts' / file)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


source_helper = helper('effect_source', 'audit_native_authored_sources.py')
geometry = helper('effect_geometry', 'refresh_native_missing_materials.py')
source = source_helper.census(project)
maps = [name for name in source['campaign'] if any(typ in (88, 89, 834) for typ in source['maps'][name]['effects'].values())]
verify = '-AAEffectTranslucencyVerifyOnly' in unreal.SystemLibrary.get_command_line()
target = project / 'Saved/ReviewArtifacts/NativeTranslucentEffects.json'
previous = json.loads(target.read_text()) if verify else None
all_hashes = lambda: {p.relative_to(content).as_posix(): digest(p) for p in content.rglob('*') if p.is_file()}
before_files = all_hashes()
allowed = set()
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
report = {'process_id': os.getpid(), 'passed': False, 'maps': {}, 'source_effect_counts': source['effect_counts'],
          'presentation': 'Native alpha 0.5; exact indexed destination TRANSLUC composition remains open'}


def snapshot(actors):
    value = {}
    for actor in actors:
        p, r, s = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
        value[actor.get_name()] = {'class': actor.get_class().get_path_name(),
            'transform': [p.x, p.y, p.z, r.pitch, r.yaw, r.roll, s.x, s.y, s.z],
            'tags': [str(t) for t in actor.get_editor_property('tags')], 'components': geometry.snapshot(actor),
            'cpd': {c.get_name(): json.loads(unreal.NativeWadArtEditor.describe_primitive_data(c))
                    for c in actor.get_components_by_class(unreal.PrimitiveComponent)}}
        if isinstance(actor, unreal.NativeWadScenery):
            value[actor.get_name()]['source_info'] = list(actor.get_source_scenery_info())
    return json.loads(json.dumps(value))


def verify_effects(name, actors):
    expected = {int(index): typ for index, typ in source['maps'][name]['effects'].items() if typ in (88, 89, 834)}
    found = {}
    for actor in actors:
        if not isinstance(actor, unreal.NativeWadScenery) or actor.get_source_type() not in (88, 89, 834):
            continue
        index = actor.get_source_thing_id()
        require(index in expected and index not in found and expected[index] == actor.get_source_type(), f'{name}: ambiguous or extra effect identity')
        info = list(actor.get_source_scenery_info())
        require(info[3] == 0x0141 and info[7] == 1, f'{name}: no-shade/translucent/passable flags changed')
        if expected[index] == 834:
            require(info[2] == 0 and info[4:7] == [6, 0, 8] and info[8:11] == [0, 1, 1], f'{name}: ELMARK rooting/frames changed')
        found[index] = actor.get_name()
    require(set(found) == set(expected), f'{name}: original source effect is missing')
    parents = {}
    for path in unreal.EditorAssetLibrary.list_assets(f'/Game/Maps/{name}_Assets/Things', recursive=False, include_folder=False):
        if any('/M_Scenery_' + resource + '_' in path for resource in ('FIRE', 'GAS', 'ELMARK')):
            material = unreal.load_asset(path)
            require(material is not None and material.get_editor_property('blend_mode') == unreal.BlendMode.BLEND_TRANSLUCENT,
                    f'{name}: source effect parent remains opaque/masked: {path}')
            parents[path] = digest(content / (path.split('.')[0][6:] + '.uasset'))
    require(parents, f'{name}: no saved native-translucent source parents')
    return {'bindings': found, 'parent_hashes': parents}


if verify:
    require(previous.get('passed') and previous['process_id'] != os.getpid(), 'Need successful refresh in a DIFFERENT Editor process')
    require(set(previous['maps']) == set(maps) and before_files == previous['saved_content_hashes'], 'Saved source/art state changed before disk verification')

for name in maps:
    package = f'/Game/Maps/{name}'
    world = unreal.EditorLoadingAndSavingUtils.load_map(package)
    require(world is not None and not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), f'{name}: missing or unsaved map')
    actors = editor.get_all_level_actors()
    before = snapshot(actors)
    if verify:
        require(before == previous['maps'][name]['saved_snapshot'], f'{name}: saved actor/geometry/art/CPD changed')
        current = json.loads(json.dumps(verify_effects(name, actors)))
        require(current == previous['maps'][name]['verified_effects'], f'{name}: disk effect bindings/parents changed')
        continue
    raw = project / f'Saved/ReviewArtifacts/NativeTranslucentEffects-{name}.json'
    raw.unlink(missing_ok=True)
    original = project / f'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/{name}.MAP'
    unreal.SystemLibrary.execute_console_command(world, f'AA.RefreshNativeWadTranslucentEffects "{original}" {name} {package} "{raw}"')
    require(raw.exists(), f'{name}: native refresh did not write a fresh result')
    native = json.loads(raw.read_text(encoding='utf-8-sig'))
    require(native.get('passed') is True and native.get('map') == package, f'{name}: native bounded refresh failed')
    after_actors = editor.get_all_level_actors()
    after = snapshot(after_actors)
    require(set(before) <= set(after), f'{name}: existing actor removed')
    require(all(after[key] == value for key, value in before.items()), f'{name}: existing actor/geometry/material identity/CPD changed')
    additions = set(after) - set(before)
    expected_new = {index for index, typ in source['maps'][name]['effects'].items() if typ == 834}
    require(all(after[key].get('source_info', [None])[0] == 834 and after[key]['source_info'][1] in expected_new for key in additions), f'{name}: unexpected added actor')
    require(native['elmark_created'] == len(additions), f'{name}: native added census differs')
    for path in native['changed_materials']:
        allowed.add(path.split('.')[0][6:] + '.uasset')
    if additions:
        allowed.add(f'Maps/{name}.umap')
        allowed.update(p.relative_to(content).as_posix() for p in (content / f'Maps/{name}_Assets/Things').glob('*_Scenery_ELMARK_*.uasset'))
    verified = verify_effects(name, after_actors)
    report['maps'][name] = {'native': native, 'added_actors': sorted(additions), 'saved_snapshot': after, 'verified_effects': verified}

after_files = all_hashes()
if verify:
    require(after_files == before_files, 'Read-only verification changed content')
    target.with_name('NativeTranslucentEffects-reload.json').write_text(json.dumps({'passed': True, 'process_id': os.getpid(),
        'refresh_process_id': previous['process_id'], 'maps': maps, 'source_effect_counts': source['effect_counts']}, indent=2))
else:
    changed = {key for key in before_files.keys() | after_files.keys() if before_files.get(key) != after_files.get(key)}
    require(changed <= allowed, f'Unexpected mesh/texture/material/world writes: {sorted(changed - allowed)}')
    report.update(passed=True, changed_assets=sorted(changed), saved_content_hashes=after_files)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(report, indent=2))
unreal.log('Source clouds and ELMARK native half-alpha preservation verified; indexed TRANSLUC remains open')
