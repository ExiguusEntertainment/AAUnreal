import unreal, pathlib, json, re, hashlib
root=pathlib.Path(unreal.Paths.project_dir())
out=pathlib.Path(unreal.Paths.project_saved_dir())/'TenGoalsPalette'
out.mkdir(parents=True,exist_ok=True)
proof=root/'ReviewArtifacts/TenGoals-20261216/PaletteMigration'
proof.mkdir(parents=True,exist_ok=True)
maps=re.findall(r'MapsToCook=\(FilePath="(/Game/Maps/[^"]+)"', (root/'Config/DefaultGame.ini').read_text())
maps=[m for m in maps if not m.endswith('/WadTown')]
assert len(maps)==30 and len(set(maps))==30
reports=[]
for m in maps:
 name=m.rsplit('/',1)[1]
 path=out/(name+'.json')
 unreal.SystemLibrary.execute_console_command(None, f'AA.RefreshNativeReservedPalette {m} "{path.as_posix()}" Apply')
 assert path.exists(),m
 data=json.loads(path.read_text(encoding='utf-8-sig'))
 assert data['passed'] and data['original_color_textures_unchanged'] and data['map_not_saved'],m
 (proof/(name+'.json')).write_text(json.dumps(data,indent=2)+'\n')
 reports.append(dict(map=m,affected=data['affected_materials'],installed=data['installed_or_existing_bindings'],preserved=data['preserved_materials']))
 print('Reserved palette migration finished:',m,reports[-1])
(proof/'Summary.json').write_text(json.dumps(dict(passed=True,maps=reports,scope='Source-index materials only; original color textures and map geometry remain unchanged.'),indent=2)+'\n')
