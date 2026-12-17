import hashlib, json, pathlib

root = pathlib.Path(__file__).resolve().parents[2]
proof = root / 'ReviewArtifacts/TenGoals-20261216'
before = json.loads((proof / 'ProtectedContent-Before.json').read_text())
prior = json.loads((proof / 'ProtectedContent-Acceptance.json').read_text())
idempotent = json.loads((proof / 'Idempotence-Before.json').read_text())
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
current = {p.relative_to(root).as_posix(): sha(p) for p in sorted((root / 'Content').rglob('*')) if p.is_file() and p.suffix in ('.uasset', '.umap')}
missing = sorted(set(before) - set(current))
changed = sorted(k for k, v in before.items() if current.get(k) != v)
unexpected = sorted(set(changed) - set(prior['changed_existing']))
idempotence_changes = sorted(k for k in set(idempotent) | set(current) if idempotent.get(k) != current.get(k))
report = dict(passed=not missing and not unexpected and not idempotence_changes,
              scope='Final repaired generated materials versus pre-migration content; all source texture, mesh, map and non-target packages must remain byte-identical. Audio was imported before this baseline.',
              before_files=len(before), current_files=len(current), missing=missing,
              unchanged_existing=len(before)-len(changed), changed_existing=changed,
              unexpected_existing_changes=unexpected,
              new_files=sorted(set(current)-set(before)),
              changed_since_idempotent_repair=idempotence_changes)
(proof / 'ProtectedContent-FinalAcceptance.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps({k: v for k, v in report.items() if k not in ('changed_existing','new_files')}))
if not report['passed']:
    raise SystemExit(1)
