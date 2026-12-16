"""Preserve map/actor/art identities while preparing candidate or canonical sprite parents.

Run refresh_sprite_lighting() in an Editor Python process after compilation;
then a DIFFERENT process runs refresh_sprite_lighting(verify_only=True).
No map is saved and no feedback mode is changed. Shared shader edits retain
legacy fixed emission until the existing source-feedback map mode is enabled.
Select selector="canonical" for source-derived all30 preparation; it requires
legacy defaults and uses a separate report. This is parent preparation only;
it neither promotes campaign lighting nor creates gameplay acceptance gates.
"""
from pathlib import Path
import hashlib
import importlib.util
import json
import os
import unreal


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def refresh_sprite_lighting(maps=None, verify_only=False, selector='candidate', report_stem=None):
    root = Path(unreal.Paths.project_dir()).resolve()
    spec = importlib.util.spec_from_file_location('sprite_geometry', root / 'Scripts/refresh_native_missing_materials.py')
    geometry = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(geometry)
    require(selector in ('candidate', 'canonical'), 'Select candidate or canonical maps explicitly')
    reference_spec = importlib.util.spec_from_file_location('sprite_reference', root / 'Scripts/source_native_lighting_reference.py')
    reference = importlib.util.module_from_spec(reference_spec)
    reference_spec.loader.exec_module(reference)
    exe = root / 'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe'
    campaign = reference.campaign(exe)
    maps = tuple(maps if maps is not None else (campaign if selector == 'canonical' else ('L30', 'L64', 'L151')))
    require(maps and len(maps) == len(set(maps)) and set(maps) <= set(campaign), 'Unknown or duplicate original campaign map')
    original_candidate_names = selector == 'candidate' and report_stem is None
    stem = report_stem or ('SpriteLightingPreservation' if selector == 'candidate' else 'SpriteLightingCanonicalParents')
    require(stem and all(c.isalnum() or c in '_-' for c in stem), 'Report stem must be a safe filename')
    if selector == 'canonical':
        require(stem != 'SpriteLightingPreservation', 'Canonical work must not overwrite original candidate proof')
    raw_stem = 'SpriteLighting' if original_candidate_names else stem
    actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    target = root / ('Saved/ReviewArtifacts/' + stem + '.json')
    previous = json.loads(target.read_text()) if verify_only else None
    content = root / 'Content'
    stat = lambda: {p.relative_to(content).as_posix(): (p.stat().st_size, p.stat().st_mtime_ns)
                    for p in content.rglob('*') if p.is_file()}
    digest = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
    map_hashes = {p.relative_to(content).as_posix(): digest(p) for p in content.rglob('*.umap')}
    before_files = stat()
    if verify_only:
        require(previous.get('selector', 'candidate') == selector and set(previous['maps']) == set(maps), 'Verification scope differs from the first process')
        require(previous['unchanged_map_hashes'] == map_hashes, 'A saved map changed since the first-process preservation proof')
    report = {'kind': 'Editor material preservation; GPU/restart gameplay checks remain separate', 'selector': selector,
              'report_stem': stem, 'source_campaign': campaign, 'maps_requested': list(maps),
              'source_ini_hashes': {f'QUEST{q}.INI': digest(exe / f'MAPDESC/QUEST{q}.INI') for q in range(7)},
              'process_id': os.getpid(), 'maps': {}, 'passed': False}
    allowed = {'WadInterface/Metadata/WorldSpriteLighting.uasset'}

    def snapshot(actors):
        result = {}
        for actor in actors:
            p, r, s = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
            row = {'transform': [p.x, p.y, p.z, r.pitch, r.yaw, r.roll, s.x, s.y, s.z], 'components': geometry.snapshot(actor),
                   'tags': sorted(str(x) for x in actor.get_editor_property('tags')), 'cpd': {}}
            for component in actor.get_components_by_class(unreal.PrimitiveComponent):
                row['cpd'][component.get_name()] = json.loads(unreal.NativeWadArtEditor.describe_primitive_data(component))
            result[actor.get_name()] = row
        return json.loads(json.dumps(result))

    for name in maps:
        package = f'/Game/Maps/{name}' if selector == 'canonical' else f'/Game/Maps/SourceLightingCandidates/{name}_SourceB'
        require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None, f'Missing selected world: {package}')
        actors = actor_api.get_all_level_actors()
        before = snapshot(actors)
        levels = [actor for actor in actors if isinstance(actor, unreal.NativeWadLevel)]
        require(len(levels) == 1, f'{name}: exactly one native WAD level is required')
        feedback_mode = levels[0].is_source_light_feedback_enabled()
        if selector == 'canonical':
            require(not feedback_mode, f'{name}: canonical defaults must remain legacy during parent preparation')
        if verify_only:
            require(before == previous['maps'][name]['protected_state'], f'{name}: disk reopen changed protected actor/component/CPD state')
            for file, expected in previous['maps'][name]['material_hashes'].items():
                require(digest(content / file) == expected, f'{name}: saved material bytes changed: {file}')
            continue
        raw = root / f'Saved/ReviewArtifacts/{raw_stem}-{name}.json'
        raw.unlink(missing_ok=True)
        unreal.SystemLibrary.execute_console_command(None, f'AA.RefreshNativeWadSpriteLighting {package} "{raw}"')
        require(raw.exists(), f'{name}: native refresh did not emit a report')
        native = json.loads(raw.read_text(encoding='utf-8-sig'))
        require(native.get('passed') is True and native.get('map_not_saved') is True and native.get('map') == package, f'{name}: native refresh failed or reported another world')
        require(isinstance(native.get('materials'), list) and native['materials'], f'{name}: native material census is absent')
        require(native.get('object_flag_definitions') == 542, f'{name}: source object header census is incomplete')
        require(levels[0].is_source_light_feedback_enabled() == feedback_mode, f'{name}: parent refresh changed the campaign lighting mode')
        require(snapshot(actors) == before, f'{name}: world transforms, geometry, material identities, collision or CPD changed')
        material_hashes = {}
        for row in native['materials']:
            package_path = row['material'].split('.')[0]
            if not package_path.startswith('/Game/'):
                continue
            file = package_path[6:] + '.uasset'
            material_hashes[file] = digest(content / file)
            if row['changed']:
                allowed.add(file)
        # An idempotent second refresh must not rewire or resave material graphs.
        second = root / f'Saved/ReviewArtifacts/{raw_stem}-{name}-second.json'
        second.unlink(missing_ok=True)
        unreal.SystemLibrary.execute_console_command(None, f'AA.RefreshNativeWadSpriteLighting {package} "{second}"')
        require(second.exists(), f'{name}: second native refresh did not emit a fresh report')
        repeated = json.loads(second.read_text(encoding='utf-8-sig'))
        require(repeated.get('passed') is True and repeated.get('map_not_saved') is True
                and repeated.get('map') == package and repeated.get('materials_upgraded') == 0,
                f'{name}: second migration failed or changed material graphs')
        require({row['material'] for row in repeated['materials']} == {row['material'] for row in native['materials']}, f'{name}: repeated material census changed')
        require({file: digest(content / file) for file in material_hashes} == material_hashes, f'{name}: idempotent repeat rewrote material bytes')
        require(levels[0].is_source_light_feedback_enabled() == feedback_mode and snapshot(actors) == before, f'{name}: second refresh changed protected world state')
        report['maps'][name] = {'protected_state': before, 'native': native, 'material_hashes': material_hashes,
                              'source_feedback_mode_unchanged': feedback_mode}

    require({p.relative_to(content).as_posix(): digest(p) for p in content.rglob('*.umap')} == map_hashes, 'Sprite refresh wrote, added or removed a map')
    if verify_only:
        require(previous['process_id'] != os.getpid(), 'Saved-art verification needs a different Editor process')
        require(previous.get('passed'), 'First-process preservation proof failed')
        require(previous.get('metadata_sha256') is None or digest(content / 'WadInterface/Metadata/WorldSpriteLighting.uasset') == previous['metadata_sha256'], 'Cooked flag metadata changed between processes')
        unreal.log(f'{selector} sprite lighting saved-art preservation verified in a separate process; campaign modes unchanged')
        return
    after_files = stat()
    changed = {file for file in before_files.keys() | after_files.keys() if before_files.get(file) != after_files.get(file)}
    require(changed <= allowed, f'Unexpected content writes: {sorted(changed - allowed)}')
    report['metadata_sha256'] = digest(content / 'WadInterface/Metadata/WorldSpriteLighting.uasset')
    report['changed_assets'] = sorted(changed)
    report['unchanged_map_hashes'] = map_hashes
    report['passed'] = True
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(report, indent=2))
    unreal.log('Sprite material preservation passed; candidate GPU, route and saved gameplay acceptance is still required')
