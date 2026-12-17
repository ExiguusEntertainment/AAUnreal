import argparse, hashlib, json, pathlib, re, subprocess
root=pathlib.next(p for p in Path(__file__).resolve().parents if (p/'UnrealAA.uproject').exists())
p=argparse.ArgumentParser();p.add_argument('name');p.add_argument('--snapshot',action='store_true');a=p.parse_args()
proof=root/'ReviewArtifacts/SinglePlayer-20261217';sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
if a.snapshot:
    files={str(f.relative_to(root)).replace('\\','/'):sha(f) for f in sorted((root/'Plugins/AmuletsAndArmorPort/Source').rglob('*')) if f.is_file() and f.suffix in ('.cpp','.h','.cs')}
    modules={n:sha(root/'Plugins/AmuletsAndArmorPort/Binaries/Win64'/('UnrealEditor-'+n+'.dll')) for n in ('AAOriginal','AAOriginalTests')}
    out=proof/(a.name+'-SourceInputs.json');data=dict(head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),files=files,modules=modules)
else:
    log=root/'Saved/Logs'/('SinglePlayer-20261217-'+a.name+'.log');raw=log.read_bytes();s=raw.decode('utf-8-sig',errors='replace')
    tests=[dict(result=m[0],name=m[1],path=m[2]) for m in re.findall(r'Test Completed\. Result=\{([^}]+)\} Name=\{([^}]+)\} Path=\{([^}]+)\}',s)]
    queue=re.findall(r'Automation Test Queue Empty (\d+) tests performed',s);starts=re.findall(r'Test Started\. Name=\{[^}]+\} Path=\{([^}]+)\}',s)
    complete=len(queue)==1 and int(queue[0])==len(tests) and sorted(starts)==sorted(t['path'] for t in tests) and len(set(starts))==len(starts)
    crash=bool(re.search(r'Unhandled Exception|=== Critical error|LogWindows: Error: Fatal error',s))
    failures=[t for t in tests if t['result']!='Success'];data=dict(complete=complete,passed=complete and not failures and not crash,success=len(tests)-len(failures),failure=len(failures),native_crash=crash,log_sha256=sha(log),tests=tests)
    out=proof/a.name/'Results.json'
if out.exists():raise SystemExit('Immutable evidence already exists: '+str(out))
out.write_text(json.dumps(data,indent=2)+'\n')
print(json.dumps({k:v for k,v in data.items() if k in ('complete','passed','success','failure','native_crash','head')}))
