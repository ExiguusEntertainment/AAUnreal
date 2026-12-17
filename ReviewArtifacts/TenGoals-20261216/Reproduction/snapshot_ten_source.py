import pathlib,hashlib,json,subprocess,sys,datetime
root=pathlib.Path(__file__).resolve().parents[2]
name=sys.argv[1]
files=sorted(p for p in (root/'Plugins/AmuletsAndArmorPort/Source').rglob('*') if p.is_file() and p.suffix in ['.cpp','.h','.cs'])
modules=[root/'Plugins/AmuletsAndArmorPort/Binaries/Win64'/f'UnrealEditor-{n}.dll' for n in ['AAOriginal','AAOriginalTests']]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),base_head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),scope='Exact working source snapshot after successful central compile, before next feature writers resume. Native proofs bind the listed module hashes.',files={p.relative_to(root).as_posix():sha(p) for p in files},modules={p.relative_to(root).as_posix():sha(p) for p in modules})
(root/'ReviewArtifacts/TenGoals-20261216'/f'{name}-SourceInputs.json').write_text(json.dumps(report,indent=2)+'\n')
print(name+' exact source/module snapshot recorded.')
