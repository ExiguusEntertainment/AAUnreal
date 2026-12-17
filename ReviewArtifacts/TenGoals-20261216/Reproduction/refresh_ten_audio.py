import unreal, pathlib, json
out=pathlib.Path(unreal.Paths.project_saved_dir())/'TenGoals'
out.mkdir(parents=True,exist_ok=True)
report=out/'WeaponAudio.json'
unreal.SystemLibrary.execute_console_command(None, f'AA.RefreshWadWeaponAudio "{report.as_posix()}" Apply')
result=json.loads(report.read_text(encoding='utf-8-sig'))
assert result['passed'] and result['applied'] and result['other_catalog_fields_exact']
assert all(row['present'] for row in result['samples'])
target=pathlib.Path(unreal.Paths.project_dir())/'ReviewArtifacts/TenGoals-20261216/WeaponAudio.json'
target.write_text(json.dumps(result,indent=2)+'\n')
