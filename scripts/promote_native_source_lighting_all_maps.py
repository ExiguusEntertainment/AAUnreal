"""Bounded all30 canonical source-light promotion AFTER PLAN267 acceptance.

Run in Editor with -ExecutePythonScript=Scripts/promote_native_source_lighting_all_maps.py.
A different Editor process adds -AASourcePromotionVerifyOnly for read-only disk proof.
Default acceptance index: Saved/ReviewArtifacts/SourceLightingPromotionAcceptance.json;
override with -AASourcePromotionAcceptance="absolute/path.json".

The index has evidence lists named source_feedback, sprite_shading,
representative_movement_combat, save_travel, performance, packaging. Each entry:
  {"report":"path/to/native.json", "native_log":"path/to/native.log",
   "native_marker":"actual native success message",
   "checks":[{"pointer":"/passed", "equals":true},
             {"pointer":"/measured_sprite_pixels", "min":16}]}
Paths resolve relative to the project. Every entry must cite an actual report,
explicit predicates AND a success marker from its native log. Evidence files are
hashed in the promotion report. An author approval boolean is never sufficient.
Representative checks do not require two new complete campaigns. Packaging is
the reviewed source-preview package; a final release still needs its own checks.

This script never prepares parents or lookup data. Run their separate bounded
preparation/reload proofs first. It refuses partial/resumed promotion; preserve
the failure report and review rather than automatically changing more maps.
"""
from pathlib import Path
import copy
import hashlib
import importlib.util
import json
import math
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


root = Path(unreal.Paths.project_dir()).resolve()
content = root / 'Content'
exe = root / 'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe'
command = unreal.SystemLibrary.get_command_line()
verify = '-AASourcePromotionVerifyOnly' in command
match = re.search(r'(?:^|\s)-AASourcePromotionAcceptance=(?:"([^"]+)"|(\S+))', command)
index_path = Path((match.group(1) or match.group(2)) if match else 'Saved/ReviewArtifacts/SourceLightingPromotionAcceptance.json')
if not index_path.is_absolute():
    index_path = root / index_path
target = root / 'Saved/ReviewArtifacts/SourceLightingCanonicalPromotion.json'


def resolve(path):
    result = Path(path)
    return result if result.is_absolute() else root / result


def load_module(name, file):
    spec = importlib.util.spec_from_file_location(name, root / 'Scripts' / file)
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


def pointer(report, path):
    require(path.startswith('/'), f'Expected explicit JSON pointer: {path}')
    value = report
    for token in path[1:].split('/'):
        token = token.replace('~1', '/').replace('~0', '~')
        value = value[int(token)] if isinstance(value, list) else value[token]
    return value


def acceptance():
    require(index_path.is_file(), f'Missing actual PLAN267 acceptance evidence index: {index_path}')
    index = json.loads(index_path.read_text(encoding='utf-8-sig'))
    records = {}
    for category in ('source_feedback', 'sprite_shading', 'representative_movement_combat', 'save_travel', 'performance', 'packaging'):
        entries = index.get(category)
        require(isinstance(entries, list) and entries, f'Missing PLAN267 evidence: {category}')
        for entry in entries:
            report_path, log_path = resolve(entry['report']), resolve(entry['native_log'])
            require(report_path.is_file() and log_path.is_file(), f'{category}: actual report/native log missing')
            result = json.loads(report_path.read_text(encoding='utf-8-sig'))
            require(result.get('passed') is not False and result.get('complete') is not False, f'{category}: native report explicitly failed/incomplete')
            marker = entry['native_marker']
            require(isinstance(marker, str) and marker.strip() and marker in log_path.read_text(encoding='utf-8-sig', errors='replace'),
                    f'{category}: native success marker missing')
            checks = entry.get('checks')
            require(isinstance(checks, list) and checks, f'{category}: native report predicates missing')
            for check in checks:
                value = pointer(result, check['pointer'])
                require(any(key in check for key in ('equals', 'min', 'max')), f'{category}: empty report predicate')
                if 'equals' in check:
                    require(type(value) is type(check['equals']) and value == check['equals'], f'{category}: {check["pointer"]} differs')
                for key, comparison in (('min', lambda a, b: a >= b), ('max', lambda a, b: a <= b)):
                    if key in check:
                        require(isinstance(value, (float, int)) and not isinstance(value, bool) and math.isfinite(value)
                                and comparison(value, check[key]), f'{category}: {check["pointer"]} violates {key}')
            for path in (report_path, log_path):
                records[str(path.resolve())] = digest(path)
    records[str(index_path.resolve())] = digest(index_path)
    return records


reference = load_module('promotion_reference', 'source_native_lighting_reference.py')
geometry = load_module('promotion_geometry', 'refresh_native_missing_materials.py')
metadata_helper = load_module('promotion_metadata', 'refresh_native_source_lighting.py')
names = reference.campaign(exe)
allowed = {f'Maps/{name}.umap' for name in names}
all_hashes = lambda: {p.relative_to(content).as_posix(): digest(p) for p in content.rglob('*') if p.is_file()}
actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
previous = json.loads(target.read_text()) if verify else None
evidence = acceptance()  # Fail before any map mutation.
before_hashes = all_hashes()
report = {'process_id': os.getpid(), 'source_campaign': names, 'acceptance_evidence_sha256': evidence,
          'maps': {}, 'passed': False, 'scope': 'Canonical source feedback promotion; native indexed-shading/cadence approximations remain recorded in PLAN267'}


def snapshot(actors):
    rows = {}
    for actor in actors:
        p, r, s = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
        rows[actor.get_name()] = {'transform': [p.x, p.y, p.z, r.pitch, r.yaw, r.roll, s.x, s.y, s.z],
            'components': geometry.snapshot(actor), 'tags': sorted(str(t) for t in actor.get_editor_property('tags')),
            'cpd': {}, 'depth': {}, 'native_level': isinstance(actor, unreal.NativeWadLevel)}
        for primitive in actor.get_components_by_class(unreal.PrimitiveComponent):
            rows[actor.get_name()]['cpd'][primitive.get_name()] = json.loads(unreal.NativeWadArtEditor.describe_primitive_data(primitive))
            rows[actor.get_name()]['depth'][primitive.get_name()] = [primitive.get_editor_property('render_custom_depth'),
                primitive.get_editor_property('custom_depth_stencil_value'), str(primitive.get_editor_property('custom_depth_stencil_write_mask'))]
    return json.loads(json.dumps(rows))


def protected(snapshot_value):
    result = copy.deepcopy(snapshot_value)
    for actor in result.values():
        if not actor['native_level']:
            continue
        for name, data in actor['cpd'].items():
            # SetEnabled publishes light only to original render surfaces. The
            # authored/default CPD, UV0..3, sprite5..6 and other actors stay exact.
            if re.fullmatch(r'Sector_\d+_(Floor|Ceiling)|Side_\d+_[012]', name):
                runtime = data['runtime']
                if len(runtime) <= 4:
                    runtime.extend([0] * (5 - len(runtime)))
                runtime[4] = '<source sector presentation>'
    return result


def loaded(name):
    package = f'/Game/Maps/{name}'
    require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None, f'{name}: missing canonical map')
    require(not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), f'{name}: refuse unsaved map changes')
    actors = actor_api.get_all_level_actors()
    levels = [actor for actor in actors if isinstance(actor, unreal.NativeWadLevel)]
    require(len(levels) == 1, f'{name}: require exactly one native level')
    level = levels[0]
    source = (exe / f'{name}.MAP').read_bytes()
    require(bytes(level.get_cooked_source_lighting_lookup_bytes()) == source, f'{name}: prepared original lookup payload missing/mismatched')
    metadata = metadata_helper.unpack_metadata(level.get_source_lighting_metadata())
    require(metadata['source_map_sha1'].lower() == hashlib.sha1(source).hexdigest(), f'{name}: source metadata digest mismatch')
    return package, actors, level, metadata


try:
    if verify:
        require(previous.get('passed') and previous['process_id'] != os.getpid(), 'Need successful promotion in a DIFFERENT Editor process')
        require(previous['source_campaign'] == names and previous['acceptance_evidence_sha256'] == evidence, 'Promotion scope/evidence changed')
        require(before_hashes == previous['saved_content_hashes'], 'Saved assets changed between promotion and verification')
    # Preflight all30 before the first save. A failed guard cannot leave other
    # unchecked maps silently promoted by a late source-payload problem.
    preflight = {}
    for name in names:
        package, actors, level, metadata = loaded(name)
        require(level.is_source_light_feedback_enabled() == verify, f'{name}: unexpected canonical mode; refuse partial/resumed promotion')
        state = snapshot(actors)
        if not verify:
            for actor in state.values():
                for component, (active, stencil, mask) in actor['depth'].items():
                    require(not active or (not 32 <= stencil <= 95 and re.search(r'\bERSM_(DEFAULT|255)\b', mask.upper()) is not None),
                            f'{name}: reserved-depth conflict on {component}: stencil {stencil}, mask {mask}')
        preflight[name] = {'protected_state': protected(state), 'metadata': metadata}
        if verify:
            require(preflight[name] == previous['maps'][name]['preserved'], f'{name}: fresh disk reopen changed protected geometry/art/CPD/owner metadata')

    if not verify:
        for name in names:
            package, actors, level, metadata = loaded(name)
            require(not level.is_source_light_feedback_enabled(), f'{name}: mode changed after preflight')
            before = snapshot(actors)
            require({'protected_state': protected(before), 'metadata': metadata} == preflight[name], f'{name}: protected state changed after preflight')
            raw = root / f'Saved/ReviewArtifacts/SourceLightingCanonicalPromotion-{name}.json'
            raw.unlink(missing_ok=True)
            unreal.SystemLibrary.execute_console_command(None, f'AA.PromoteNativeWadSourceLighting {package} "{exe / (name + ".MAP")}" "{raw}"')
            require(raw.exists(), f'{name}: native promotion did not emit a fresh report')
            native = json.loads(raw.read_text(encoding='utf-8-sig'))
            require(native.get('passed') is True and native.get('map') == package and native.get('source_feedback_enabled') is True,
                    f'{name}: native guarded promotion failed')
            after = snapshot(actors)
            require(protected(after) == preflight[name]['protected_state'], f'{name}: promotion changed protected actor/component/material/CPD/depth state')
            require(metadata_helper.unpack_metadata(level.get_source_lighting_metadata()) == metadata, f'{name}: source metadata/owners changed')
            require(level.is_source_light_feedback_enabled() and bytes(level.get_cooked_source_lighting_lookup_bytes()) == (exe / f'{name}.MAP').read_bytes(),
                    f'{name}: wrong promoted mode/payload')
            diffs = []
            for actor_name, row in before.items():
                for component, data in row['cpd'].items():
                    current = after[actor_name]['cpd'][component]
                    if data != current:
                        diffs.append({'actor': actor_name, 'component': component, 'before': data, 'after': current})
            report['maps'][name] = {'native': native, 'preserved': preflight[name], 'allowed_runtime_sector_light_differences': diffs}
    after_hashes = all_hashes()
    if verify:
        require(before_hashes == after_hashes, 'Read-only verification changed content')
        target.with_name('SourceLightingCanonicalPromotion-reload.json').write_text(json.dumps(
            {'passed': True, 'process_id': os.getpid(), 'promotion_process_id': previous['process_id'], 'maps': names,
             'acceptance_evidence_sha256': evidence}, indent=2))
    else:
        changed = {key for key in before_hashes.keys() | after_hashes.keys() if before_hashes.get(key) != after_hashes.get(key)}
        require(changed <= allowed, f'Unexpected art/material/mesh/texture/other-world writes: {sorted(changed - allowed)}')
        require(acceptance() == evidence, 'Acceptance evidence changed during promotion')
        report.update(passed=True, changed_maps=sorted(changed), saved_content_hashes=after_hashes)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(json.dumps(report, indent=2))
except Exception as failure:
    report['error'] = str(failure)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.with_name('SourceLightingCanonicalPromotion-failure.json').write_text(json.dumps(report, indent=2))
    raise
unreal.log('All30 canonical source-light promotion disk preservation passed; final Shipping verification remains separate')
