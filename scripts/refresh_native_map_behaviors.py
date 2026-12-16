"""Refresh only map behaviors; verify existing actors and mesh bytes in a fresh process."""
from pathlib import Path
import hashlib
import importlib.util
import json
import struct
import unreal

MAPS = ('L12', 'L34', 'L301', 'L30', 'L75', 'L10', 'L52', 'L41', 'L44', 'L70', 'L40')

def require(ok, message):
    if not ok:
        raise RuntimeError(message)

def digest(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True).encode()).hexdigest()

def source_things(path):
    b = path.read_bytes()
    magic, count, directory = struct.unpack_from('<4sii', b)
    require(magic in (b'PWAD', b'IWAD'), 'Invalid source map')
    for i in range(count):
        off, size, name = struct.unpack_from('<ii8s', b, directory+i*16)
        if name.rstrip(b'\0') == b'THINGS':
            return list(struct.iter_unpack('<hhHHH', b[off:off+size]))
    raise RuntimeError('Missing THINGS')

def refresh_map_behaviors(refresh=True):
    project = Path(unreal.Paths.project_dir()).resolve()
    spec = importlib.util.spec_from_file_location('aa_preservation', project/'scripts/refresh_native_missing_materials.py')
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    destination = project/'Saved/ReviewArtifacts/ParityRound-map-refresh.json'
    destination.parent.mkdir(parents=True, exist_ok=True)
    report = {} if refresh else json.loads(destination.read_text(encoding='utf-8'))
    for name in MAPS:
        path = project/f'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/{name}.MAP'
        things = source_things(path)
        expected = {i: row[3] for i, row in enumerate(things) if row[3] in (31, 88, 89)}
        filename = project/f'Content/Maps/{name}.umap'
        prior_file_hash = hashlib.sha256(filename.read_bytes()).hexdigest()
        world = unreal.EditorLoadingAndSavingUtils.load_map(str(filename))
        require(world is not None, f'Could not open {name}')
        def snapshot():
            actors, meshes = {}, {}
            for a in editor.get_all_level_actors():
                p, r, s = a.get_actor_location(), a.get_actor_rotation(), a.get_actor_scale3d()
                components = helper.snapshot(a)
                actors[a.get_path_name()] = {'class': a.get_class().get_path_name(), 'label': a.get_actor_label(),
                    'tags': [str(t) for t in a.tags], 'components': components,
                    'transform': ((p.x,p.y,p.z),(r.pitch,r.yaw,r.roll),(s.x,s.y,s.z))}
                meshes.update(helper.mesh_hashes(project, components))
            return {'actors': actors, 'meshes': meshes}
        def verify():
            found = {}
            level = None
            for a in editor.get_all_level_actors():
                if isinstance(a, unreal.NativeWadLevel):
                    level = a
                if isinstance(a, unreal.NativeWadMapHazard):
                    i = a.get_source_thing_id()
                    require(i in expected and i not in found and a.get_source_type() == expected[i], f'{name}: wrong or duplicate hazard')
                    found[i] = a.get_path_name()
            require(set(found) == set(expected), f'{name}: missing authored hazards')
            require(level is not None, f'{name}: no native level')
            info = json.loads(level.describe_source_map_behaviors())
            limits = info['virtual_limits']
            require(bool(limits) == any(row[3] == 1520 for row in things), f'{name}: virtual limit omission')
            dagger = []
            for g in info['pickup_generators']:
                if g['type'] == 200:
                    require(g['starts_active'] and g['pool_types'] == [200], 'Dagger source definition/pool differs')
                    require(abs(g['interval']-1.0) < 1e-6, 'Dagger source interval differs')
                    dagger.append(g['id'])
            require(bool(dagger) == (name == 'L301'), f'{name}: wrong dagger generator registration')
            return {'hazards': {str(k):v for k,v in found.items()}, 'virtual_limits': limits, 'dagger_generators': dagger}
        if refresh:
            before = snapshot()
            unreal.SystemLibrary.execute_console_command(world, f'AA.RefreshNativeWadMapBehaviors "{path}" {name} /Game/Maps/{name}')
            bindings = verify()
            after = snapshot()
            require(set(before['actors']) <= set(after['actors']), f'{name}: existing actor removed')
            for p, state in before['actors'].items():
                require(after['actors'][p] == state, f'{name}: existing actor/components/materials changed: {p}')
            require(after['meshes'] == before['meshes'], f'{name}: original mesh bytes changed')
            report[name] = {'source_sha256': hashlib.sha256(path.read_bytes()).hexdigest(), 'before_map_sha256': prior_file_hash,
                'existing_actors': len(before['actors']), 'added_actors': sorted(set(after['actors'])-set(before['actors'])),
                'all_existing_actor_state_sha256': digest(before['actors']), 'saved_snapshot_sha256': digest(after),
                'preserved_mesh_sha256': before['meshes'], **bindings}
        else:
            require(verify() == {k:report[name][k] for k in ('hazards','virtual_limits','dagger_generators')}, f'{name}: fresh source bindings changed')
            require(digest(snapshot()) == report[name]['saved_snapshot_sha256'], f'{name}: fresh saved actor/art/geometry differs')
        unreal.log(f'Verified {name}: {len(expected)} authored hazards; prior actor geometry/materials preserved; fresh={not refresh}')
    if refresh:
        destination.write_text(json.dumps(report, indent=2), encoding='utf-8')
    else:
        (destination.parent/'ParityRound-map-fresh-verification.json').write_text(json.dumps({'passed': True, 'maps': list(MAPS), 'scope': 'Independent fresh Editor process reloaded all saved bindings and actor/component/mesh hashes.'}, indent=2), encoding='utf-8')

if __name__ == '__main__':
    refresh_map_behaviors()
