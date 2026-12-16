"""Prepare/rebind original full-type item colors; -AAItemPaletteVerifyOnly reloads saved proof."""
from pathlib import Path
import copy
import hashlib
import importlib.util
import json
import re
import unreal

root=Path(unreal.Paths.project_dir()).resolve()
verify='-AAItemPaletteVerifyOnly' in unreal.SystemLibrary.get_command_line()
def module(name,file):
    spec=importlib.util.spec_from_file_location(name,root/'scripts'/file)
    value=importlib.util.module_from_spec(spec);spec.loader.exec_module(value);return value
reference=module('item_palette_campaign','source_native_lighting_reference.py')
preservation=module('item_palette_preservation','refresh_native_missing_materials.py')
names=reference.campaign(root/'Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe')
editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
destination=root/'Saved/ReviewArtifacts/ItemPalettes.json';destination.parent.mkdir(parents=True,exist_ok=True)
native_reports=Path(unreal.Paths.project_saved_dir()).resolve()/'ReviewArtifacts/ItemPalettes'
native_reports.mkdir(parents=True,exist_ok=True)
prior=json.loads(destination.read_text(encoding='utf-8')) if verify else None
def require(value,message):
    if not value:raise RuntimeError(message)
def hashes():
    return {p.relative_to(root/'Content').as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (root/'Content').rglob('*') if p.is_file()}
def snapshot():
    result={}
    for a in editor.get_all_level_actors():
        p,r,s=a.get_actor_location(),a.get_actor_rotation(),a.get_actor_scale3d()
        result[a.get_path_name()]={'class':a.get_class().get_path_name(),'tags':[str(t) for t in a.tags],
            'transform':[p.x,p.y,p.z,r.pitch,r.yaw,r.roll,s.x,s.y,s.z],'components':preservation.snapshot(a)}
    return json.loads(json.dumps(result))
def normalized(state,changed):
    result=copy.deepcopy(state)
    for path in changed:
        actor,component=path.rsplit('.',1)
        require(actor in result and component in result[actor]['components'],'Unexpected changed component '+path)
        row=result[actor]['components'][component]
        require(bool(row['materials']),'Missing effective material '+path)
        row['materials'][0]='<verified source palette binding>'
        row['overrides']=['<verified source palette binding>']+row['overrides'][1:]
    return result
before=hashes();staged=[];report={'passed':False,'maps':{},'scope':'Original full-type color tables for static inventory/ready/world item CPCs; custom art preserved.'}
for name in names:
    package='/Game/Maps/'+name
    require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None,name+': missing map')
    state=snapshot();path=native_reports/(name+'-ItemPalette-preflight.json')
    require(unreal.NativeWadArtEditor.refresh_item_palette_art(package,str(path),False),name+': native preflight failed')
    native=json.loads(path.read_text(encoding='utf-8'))
    require(native['passed'] and native['nonart_catalog_exact'],name+': invalid native proof')
    if verify:
        require(state==prior['maps'][name]['saved'],name+': fresh actor/art/geometry changed')
        require(sum(i['actor_bindings'] for i in native['items'])==0,name+': generated legacy binding remains')
    staged.append((name,package,state))
for name,package,state in staged:
    if not verify:
        require(unreal.EditorLoadingAndSavingUtils.load_map(package) is not None,name+': missing map')
        require(snapshot()==state,name+': preflight state changed')
        path=native_reports/(name+'-ItemPalette-apply.json')
        require(unreal.NativeWadArtEditor.refresh_item_palette_art(package,str(path),True),name+': native refresh failed')
        native=json.loads(path.read_text(encoding='utf-8'));changed={p for i in native['items'] for p in i['changed_components']}
        saved=snapshot()
        require(normalized(state,changed)==normalized(saved,changed),name+': unrelated actor/art/geometry changed')
        report['maps'][name]={'saved':saved,'native':native}
    else:report['maps'][name]=prior['maps'][name]
after=hashes()
if verify:require(after==prior['saved_content_hashes'],'Fresh verification changed Content')
else:
    allowed={'Maps/'+n+'.umap' for n in names}|{'WadInterface/Graphics/ClassicHud.uasset'}
    def allowed_variant(path):
        return re.fullmatch(r'(?:WadInterface/Inventory/Things/[MT]_|WadWorldArt/Items/T_)[^/]+_Color(?:0[1-9]|1[0-5])\.uasset',path) is not None
    require(all(before.get(p)==after.get(p) or p in allowed or allowed_variant(p) for p in before.keys()|after.keys()),'Unrelated Content changed')
report.update(passed=True,saved_content_hashes=after)
target=destination.with_name('ItemPalettesFreshVerification.json') if verify else destination
target.write_text(json.dumps(report,indent=2),encoding='utf-8')
unreal.log('Original item palette refresh passed; fresh disk verification='+str(verify))
