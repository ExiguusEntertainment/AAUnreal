"""READ-ONLY all30 full-type creature identity/portrait/palette audit.

Run in Editor after compiling the existing GetLookSourceType Blueprint getter.
No refresh/save command is issued. Source-only full types without authored
placements/generators are listed separately, not invented in campaign maps.
An artist override or missing provenance is reported as unsupported and never
rewritten. Existing refresh_native_world_art.py is the separate bounded art
migration path if the audit finds old provenance; review that plan before use.
"""
from pathlib import Path
from collections import Counter
import hashlib
import importlib.util
import json
import os
import re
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


project = Path(unreal.Paths.project_dir()).resolve()
content = project / 'Content'


def helper(name, file):
    spec = importlib.util.spec_from_file_location(name, project / 'Scripts' / file)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


source = helper('packed_source_audit', 'audit_native_authored_sources.py').census(project)
geometry = helper('packed_geometry_audit', 'refresh_native_missing_materials.py')
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
art = project / 'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Resources/ArtFinal'
all_hashes = lambda: {p.relative_to(content).as_posix(): digest(p) for p in content.rglob('*') if p.is_file()}
before_files = all_hashes()
report = {'passed': False, 'process_id': os.getpid(), 'maps': {}, 'actual_packed_counts': {},
    'source_packed_counts': source['packed_counts'],
    'unused_source_packed_logic_types': sorted(set(t for t in source['source_logic_types'] if t >= 4096) - set(source['packed_counts'])),
    'packed_generator_types': {typ: count for typ, count in source['generator_type_counts'].items() if typ >= 4096},
    'scope': 'Read-only source placement/full identity/checkpoint-tag and exact original portrait palette provenance audit; broader AI and fixed-point motion remain separate'}
destination = project / 'Saved/ReviewArtifacts/AllSourcePackedCreatureAudit.json'
if destination.exists():
    prior_bytes = destination.read_bytes()
    prior = json.loads(prior_bytes.decode('utf-8-sig'))
    if not prior.get('passed'):
        # Retain the actual failed attempt before publishing a new audit.
        archive = destination.with_name(destination.stem + '-failed-' + hashlib.sha256(prior_bytes).hexdigest()[:12] + '.json')
        if not archive.exists():
            archive.write_bytes(prior_bytes)
actual = Counter()


def state(actors):
    return json.loads(json.dumps({actor.get_name(): {'tags': [str(t) for t in actor.get_editor_property('tags')],
        'components': geometry.snapshot(actor), 'cpd': {component.get_name(): json.loads(unreal.NativeWadArtEditor.describe_primitive_data(component))
        for component in actor.get_components_by_class(unreal.PrimitiveComponent)}} for actor in actors}))


def connected_portrait_textures(material):
    # GetUsedTextures reads COMPILED shader-resource uniform expressions and
    # may legitimately return [] in an asset-only/null-RHI commandlet. Inspect
    # the saved output graph itself instead; never infer a T_ name from M_.
    library = unreal.MaterialEditingLibrary
    emission = library.get_material_property_input_node(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    require(emission is not None, f'Portrait has no actual emission output: {material.get_path_name()}')
    queue = [emission]
    for property in (unreal.MaterialProperty.MP_OPACITY_MASK, unreal.MaterialProperty.MP_OPACITY):
        node = library.get_material_property_input_node(material, property)
        if node is not None:
            queue.append(node)
    seen, samples, graph = set(), {}, []
    while queue:
        node = queue.pop()
        if node is None or node.get_path_name() in seen:
            continue
        require(len(seen) < 512, f'Portrait output graph exceeds bounded source inspection: {material.get_path_name()}')
        seen.add(node.get_path_name())
        inputs = [value for value in library.get_inputs_for_material_expression(material, node) if value is not None]
        row = {'node': node.get_path_name(), 'class': node.get_class().get_path_name(),
               'connected_inputs': [value.get_path_name() for value in inputs]}
        if isinstance(node, unreal.MaterialExpressionTextureSample):
            texture = node.get_editor_property('texture')
            require(texture is not None, f'Actual connected portrait sample is unbound: {node.get_path_name()}')
            samples[texture.get_path_name()] = texture
            row['actual_texture'] = texture.get_path_name()
        graph.append(row)
        queue.extend(inputs)
    require(samples, f'Actual connected portrait output graph has no bound texture: {material.get_path_name()}')
    return list(samples.values()), {'method': 'Saved emissive/opacity output graph connectivity, independent of compiled shader availability',
        'compiled_shader_texture_count': len(library.get_used_textures(material)), 'connected_graph': graph}


try:
    for name in source['campaign']:
        expected = source['maps'][name]['packed_creatures']
        package = f'/Game/Maps/{name}'
        require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None, f'{name}: missing saved canonical map')
        require(not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), f'{name}: refuse unsaved map changes')
        actors = editor.get_all_level_actors()
        before = state(actors)
        art_report = json.loads(unreal.NativeWadArtEditor.describe_world_art(package)) if expected else {'textures': []}
        textures = {row['asset']: row for row in art_report['textures']}
        found = {}
        checkpoint_tags = set()
        for actor in actors:
            if not isinstance(actor, unreal.NativeWadGuardian):
                continue
            typ = actor.get_look_source_type()
            if typ < 4096:
                continue
            tags = [str(tag) for tag in actor.get_editor_property('tags')]
            ids = {int(match.group(1)) for tag in tags if (match := re.search(r'\bThing (\d+)$', tag))}
            resolution = 'original Thing tag'
            if not ids and name == 'L44' and typ == 50158 and 'WAD Creature Elymas' in tags:
                # The retained boss importer deliberately owns this checkpoint
                # tag rather than a Thing suffix. Native full-type recovery plus
                # the sole authored50158 row establishes the exact identity;
                # do not retag or rewrite that legacy checkpoint owner.
                ids = {index for index, original_type in expected.items() if original_type == 50158}
                resolution = 'native full-type getter, retained exact boss tag and sole original full-type placement'
            require(len(ids) == 1, f'{name}: packed actor lacks unambiguous original Thing identity: {actor.get_name()}')
            index = ids.pop()
            require(index in expected and index not in found and expected[index] == typ, f'{name}: packed identity was flattened, swapped, duplicated or invented')
            require(tags and tags[0] not in checkpoint_tags, f'{name}: packed checkpoint identity collides')
            checkpoint_tags.add(tags[0])
            profile_type = actor.get_source_type()
            require(profile_type in (0, typ), f'{name}: native Look and stored profile identities conflict')
            material = actor.get_portrait_material()
            require(isinstance(material, unreal.Material), f'{name}: original source portrait parent missing or overridden')
            samples, texture_binding_diagnostics = connected_portrait_textures(material)
            palette = (art / f'COLORIZE/COLORT{typ >> 12:02d}').read_bytes()
            require(len(palette) == 256, f'{name}: malformed original packed palette')
            palette_hash = hashlib.sha1(palette).hexdigest()
            witnesses = []
            for sample in samples:
                row = textures.get(sample.get_path_name())
                require(row and typ in row.get('full_source_types', []), f'{name}: actual portrait sample lacks exact full-type source provenance')
                require(row.get('variant_sha1', '').lower() == palette_hash, f'{name}: packed color table differs from original palette')
                original = art / row['source']
                require(original.is_file() and hashlib.sha1(original.read_bytes()).hexdigest() == row.get('source_sha1', '').lower(), f'{name}: original portrait CPC identity mismatch')
                require(row.get('pixel_sha1') == row.get('expected_mip_sha1') and row.get('pixel_sha1'), f'{name}: actual portrait pixels differ from recorded original expansion')
                require(row.get('palette') == 1, f'{name}: world portrait must use the approved world palette')
                witnesses.append(row)
            found[index] = {'actor': actor.get_name(), 'source_type': typ, 'stored_profile_type': profile_type,
                'checkpoint_tag': tags[0], 'source_id_resolution': resolution, 'material': material.get_path_name(),
                'texture_binding_diagnostics': texture_binding_diagnostics, 'actual_portrait_sources': witnesses}
            actual[typ] += 1
        require(set(found) == set(expected), f'{name}: authored packed creature placement is missing')
        require(state(actors) == before, f'{name}: read-only audit changed actor/art/CPD state')
        report['maps'][name] = {'source_map_sha256': source['maps'][name]['map_sha256'], 'bindings': found}
    require(dict(actual) == source['packed_counts'], 'All30 full-type saved actor census differs from original source')
    require(all_hashes() == before_files, 'Read-only audit changed Content files')
    require(not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), 'Read-only audit dirtied a map')
    report.update(passed=True, actual_packed_counts=dict(actual), unchanged_content_sha256=before_files)
except Exception as failure:
    report['error'] = str(failure)
    raise
finally:
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(report, indent=2))
unreal.log('All30 saved packed creature identities and actual portrait source palettes match immutable original records')
