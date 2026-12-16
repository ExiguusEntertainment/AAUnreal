"""Bounded PLAN266 migration. Run again with -AAEvilKnightArmorVerifyOnly in a fresh Editor."""
from pathlib import Path
import hashlib
import importlib.util
import json
import unreal

root = Path(unreal.Paths.project_dir()).resolve()
verify = '-AAEvilKnightArmorVerifyOnly' in unreal.SystemLibrary.get_command_line()
destination = root/'Saved/ReviewArtifacts/EvilKnightArmor.json'
destination.parent.mkdir(parents=True, exist_ok=True)
native_reports = Path(unreal.Paths.project_saved_dir()).resolve()/'ReviewArtifacts/EvilKnightArmor'
native_reports.mkdir(parents=True, exist_ok=True)
prior = json.loads(destination.read_text(encoding='utf-8')) if verify else None
spec = importlib.util.spec_from_file_location('evil_armor_preservation', root/'scripts/refresh_native_missing_materials.py')
preservation = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preservation)
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def require(value, message):
    if not value:
        raise RuntimeError(message)
def snapshot():
    result = {}
    for actor in editor.get_all_level_actors():
        p,r,s = actor.get_actor_location(),actor.get_actor_rotation(),actor.get_actor_scale3d()
        result[actor.get_path_name()] = {'class':actor.get_class().get_path_name(), 'tags':[str(t) for t in actor.tags],
            'transform':[p.x,p.y,p.z,r.pitch,r.yaw,r.roll,s.x,s.y,s.z], 'components':preservation.snapshot(actor)}
    return json.loads(json.dumps(result))
def hashes():
    return {p.relative_to(root/'Content').as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
        for p in (root/'Content').rglob('*') if p.is_file()}
before = hashes()
report = {'passed':False, 'maps':{}, 'scope':'Only base4080 serialized armor0->plate2; saved actor/art/geometry preserved.'}
staged=[]; placed=pool=0
# Preflight every target before the first save.
for name in ('L231','L75','L10'):
    package='/Game/Maps/'+name
    require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None, name+': missing map')
    state=snapshot()
    path=native_reports/(name+'-EvilKnightArmor-preflight.json')
    require(unreal.NativeWadArtEditor.refresh_evil_knight_armor(package,str(path),False), name+': native preflight failed')
    native=json.loads(path.read_text(encoding='utf-8'))
    for row in native['actors']:
        tags=state[row['actor']]['tags']
        if any(t.startswith('WAD Generator ') for t in tags):pool+=1
        else:placed+=1
        if verify:require(row['after_armor']==2,name+': saved armor is not plate')
    if verify:require(state==prior['maps'][name]['preserved'],name+': fresh actor/art/geometry differs')
    staged.append((name,package,state))
require((placed,pool)==(28,16),f'Expected 28 placed / 16 pool, got {placed}/{pool}')
for name,package,state in staged:
    if not verify:
        require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None,name+': reload failed')
        require(snapshot()==state,name+': preflight state changed')
        path=native_reports/(name+'-EvilKnightArmor-apply.json')
        require(unreal.NativeWadArtEditor.refresh_evil_knight_armor(package,str(path),True),name+': native apply failed')
        require(snapshot()==state,name+': actor/art/geometry changed')
        require(unreal.EditorLoadingAndSavingUtils.save_map(unreal.EditorLevelLibrary.get_editor_world(),package),name+': save failed')
    report['maps'][name]={'preserved':state}
after=hashes()
if verify:require(after==prior['saved_content_hashes'],'Fresh verification changed saved content')
else:
    allowed={'Maps/'+n+'.umap' for n,_,_ in staged}
    require(before.keys()==after.keys() and all(before[p]==after[p] for p in before if p not in allowed),'Unrelated asset changed')
report.update(passed=True,placed=placed,pool=pool,saved_content_hashes=after)
target=destination.with_name('EvilKnightArmorFreshVerification.json') if verify else destination
target.write_text(json.dumps(report,indent=2),encoding='utf-8')
unreal.log('Evil Knight armor migration verification passed: 28 placed, 16 pool; fresh='+str(verify))
