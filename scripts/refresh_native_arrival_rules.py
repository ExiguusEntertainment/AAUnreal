"""Refresh only source arrival metadata and stored L44 opcode; verify in a fresh Editor."""
from pathlib import Path
import hashlib
import importlib.util
import json
import os
import unreal


def refresh_arrival_rules(verify_only=False):
    root = Path(unreal.Paths.project_dir()).resolve()
    spec = importlib.util.spec_from_file_location('arrival_geometry', root / 'scripts/refresh_native_missing_materials.py')
    helper = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(helper)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    target = root / 'Saved/ReviewArtifacts/ParityNext-arrival-refresh.json'
    previous = json.loads(target.read_text()) if verify_only else None
    report = {'process_id': os.getpid(), 'maps': {}, 'passed': False}
    if verify_only:
        assert previous['process_id'] != os.getpid()
    for name in ('L301', 'L531', 'L44'):
        package = '/Game/Maps/' + name
        world = unreal.EditorLoadingAndSavingUtils.load_map(package)
        assert world is not None
        def snapshot():
            result = {}
            for actor in actors.get_all_level_actors():
                p, r, s = actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()
                result[actor.get_name()] = {'class': actor.get_class().get_path_name(),
                    'tags': [str(t) for t in actor.tags], 'transform': [p.x,p.y,p.z,r.pitch,r.yaw,r.roll,s.x,s.y,s.z],
                    'components': helper.snapshot(actor)}
            return json.loads(json.dumps(result))
        source = root / f'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/{name}.MAP'
        def rules():
            raw = root / f'Saved/ReviewArtifacts/ParityNext-arrival-{name}-{"verify" if verify_only else "refresh"}.json'
            if raw.exists():
                raw.unlink()
            unreal.SystemLibrary.execute_console_command(None, f'AA.VerifyNativeWadArrivalRules "{source}" {package} "{raw}"')
            assert raw.exists(), name + ': native saved-rule verification failed'
            result = json.loads(raw.read_text(encoding='utf-8-sig'))
            assert result['passed']
            return result
        before = snapshot()
        if verify_only:
            assert rules() == previous['maps'][name]['rules'], name + ': saved rules changed'
            assert before == previous['maps'][name]['protected_state'], name + ': protected state changed on reopen'
            assert hashlib.sha256((root / f'Content/Maps/{name}.umap').read_bytes()).hexdigest() == previous['maps'][name]['sha256']
            continue
        source = root / f'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/{name}.MAP'
        command = (f'AA.RefreshNativeWadStoredDoorUnlock "{source}" {package}' if name == 'L44'
                   else f'AA.RefreshNativeWadDayNight "{source}" {package}')
        unreal.SystemLibrary.execute_console_command(None, command)
        assert snapshot() == before, name + ': unexpected geometry, art, actor or collision edits'
        report['maps'][name] = {'protected_state': before, 'rules': rules(),
            'sha256': hashlib.sha256((root / f'Content/Maps/{name}.umap').read_bytes()).hexdigest()}
    if verify_only:
        assert previous['passed']
        unreal.log('Arrival rules saved-map preservation verified in a separate process')
        return
    report['passed'] = True
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(report, indent=2))
    unreal.log('Arrival rules map preservation passed; runtime selection and script tests are separate')
