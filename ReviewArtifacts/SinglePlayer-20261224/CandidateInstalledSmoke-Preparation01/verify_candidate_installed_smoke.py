#!/usr/bin/env python3
"""Independently accept the bounded candidate installed-payload UI + fresh-process reload.

Read-only for installation, payload, profiles and prior proof. Writes one exclusive
acceptance and exact producer copies. Run AFTER smoke and BEFORE own uninstall.
This does not certify bootstrap/shortcuts/human upgrade/audio or a fresh campaign.
"""
import argparse
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import sys

NATIVE = Path('UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe')


def need(ok, message):
    if not ok:
        raise ValueError(message)


def norm(path):
    return str(Path(path).resolve()).casefold()


def utc(value):
    result = dt.datetime.fromisoformat(value.replace('Z', '+00:00'))
    need(result.tzinfo is not None, 'Timestamp lacks timezone')
    return result


def primary_identity():
    import winreg
    key = r'Software\Microsoft\Windows\CurrentVersion\Uninstall\{5D4C82C4-2116-4307-81A7-1CF8048C7781}_is1'
    try:
        handle = winreg.OpenKey(winreg.HKEY_CURRENT_USER, key)
    except FileNotFoundError:
        return None
    result = {}
    with handle:
        for name in ('DisplayName', 'DisplayVersion', 'InstallLocation', 'UninstallString', 'QuietUninstallString', 'InstallDate'):
            try:
                result[name] = winreg.QueryValueEx(handle, name)[0]
            except FileNotFoundError:
                result[name] = None
    return result


class Audit:
    def __init__(self):
        self.inputs = {}

    def sha(self, path):
        path = Path(path).resolve(strict=True)
        before = path.stat()
        h = hashlib.sha256()
        with path.open('rb') as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b''):
                h.update(block)
        after = path.stat()
        need((before.st_size, before.st_mtime_ns) == (after.st_size, after.st_mtime_ns), f'Input changed during audit: {path}')
        row = {'bytes': after.st_size, 'sha256': h.hexdigest()}
        key = str(path)
        need(key not in self.inputs or self.inputs[key] == row, f'Input changed between reads: {path}')
        self.inputs[key] = row
        return h.hexdigest()

    def json(self, path):
        digest = self.sha(path)
        raw = Path(path).read_bytes()
        need(hashlib.sha256(raw).hexdigest() == digest, 'JSON changed while reading')
        return json.loads(raw.decode('utf-8-sig'))

    def tree(self, record):
        root = Path(record['root'])
        need(root.exists() is record['exists'], f'Tree existence changed: {root}')
        files = record['files']
        indexed = {}
        for row in files:
            relative = Path(row['relative'])
            need(not relative.is_absolute() and '..' not in relative.parts, 'Unsafe tree relative path')
            key = relative.as_posix().casefold()
            need(key not in indexed, 'Duplicate tree relative path')
            indexed[key] = row
        if not root.exists():
            need(not files, 'Absent tree lists files')
            return
        need(not root.is_symlink() and not getattr(root, 'is_junction', lambda: False)(), f'Reparse root: {root}')
        actual = {}
        for path in root.rglob('*'):
            need(not path.is_symlink() and not getattr(path, 'is_junction', lambda: False)(), f'Reparse child: {path}')
            if path.is_file():
                actual[path.relative_to(root).as_posix().casefold()] = path
        need(actual.keys() == indexed.keys(), f'Exact tree census changed: {root}')
        for key, path in actual.items():
            need(path.stat().st_size == indexed[key]['bytes'] and self.sha(path) == indexed[key]['sha256'].lower(), f'Tree bytes changed: {path}')


def save_options(path):
    """Decode root tagged fields; an archived world also has PlayerOptions."""
    raw = path.read_bytes()

    def string(at):
        need(at + 4 <= len(raw), 'Truncated checkpoint string')
        n = struct.unpack_from('<i', raw, at)[0]
        need(0 < n < 1000000 and at + 4 + n <= len(raw), 'Invalid checkpoint string extent')
        value = raw[at + 4:at + 3 + n]
        need(raw[at + 3 + n] == 0, 'Unterminated checkpoint string')
        return value.decode('utf-8'), at + 4 + n

    def complete_type(at, depth=0):
        need(depth < 16, 'Checkpoint type recursion exceeded')
        name, at = string(at)
        need(at + 4 <= len(raw), 'Truncated complete type')
        count = struct.unpack_from('<i', raw, at)[0]
        at += 4
        need(0 <= count < 16, 'Invalid complete type arity')
        for _ in range(count):
            _, at = complete_type(at, depth + 1)
        return name, at

    need(len(raw) > 30 and raw[:4] == b'GVAS' and struct.unpack_from('<i', raw, 4)[0] == 3, 'Unsupported GVAS header')
    # GVAS v3: package UE4/UE5 versions, engine 3xuint16 + changelist,
    # branch FString, custom-version-format/count + GUID/int32 entries.
    _, i = string(26)
    need(i + 8 <= len(raw), 'Truncated custom version header')
    version_format, count = struct.unpack_from('<ii', raw, i)
    need(version_format == 3 and 0 <= count < 1000, 'Unsupported custom version header')
    i += 8 + count * 20
    cls, i = string(i)
    need(cls == '/Script/AAOriginal.NativeWadCheckpoint', 'Wrong checkpoint class')
    need(i < len(raw) and raw[i] == 0, 'Unsupported root serialization control byte')
    i += 1
    fields = {}
    while True:
        name, i = string(i)
        if name == 'None':
            break
        need(name not in fields, 'Duplicate root save field')
        typ, i = complete_type(i)
        need(i + 5 <= len(raw), 'Truncated property tag')
        size, flags = struct.unpack_from('<iB', raw, i)
        i += 5
        need(flags & ~0x18 == 0 and size >= 0 and i + size <= len(raw), 'Unsupported property extent/flags')
        fields[name] = (typ, i, i + size)
        i += size

    def root_string(name):
        need(name in fields, 'Missing root field ' + name)
        typ, start, end = fields[name]
        need(typ == 'StrProperty', 'Wrong root string type')
        value, after = string(start)
        need(after == end, 'Trailing root string bytes')
        return value

    need(root_string('LevelPackage') == '/Game/Maps/L30', 'Character checkpoint has wrong map')
    value = root_string('PlayerOptions')
    options = {}
    for token in value.split('?'):
        if '=' in token:
            key, val = token.split('=', 1)
            need(key not in options, 'Duplicate checkpoint option')
            options[key] = val
    need(options.get('WadClass') == '2' and options.get('WadLevel') == '1'
         and bytes.fromhex(options.get('WadNameHex', '')).decode() == 'Loop9 Mage', 'Checkpoint named Mage identity/earned level differs')
    return {'class': 2, 'level': 1, 'name': 'Loop9 Mage', 'slot': options.get('WadCharacterSlot')}


def verify(audit, proof, expected_source_commit):
    bind = audit.json(proof / 'SmokeBinding.json')
    need(bind.get('sourceCommit') == expected_source_commit and bind.get('freshSmokeProfile') is True
         and bind.get('finalCampaignProfilesNotUsed') is True and bind.get('muted') is True
         and bind.get('renderer') == 'RenderOffscreen', 'candidate smoke binding differs')
    need(norm(bind['proof']) == norm(proof), 'Wrong proof binding')
    for name in ('run_candidate_installed_smoke.ps1', 'verify_candidate_installed_smoke.py'):
        need(audit.sha(proof / 'ExecutionProducers' / name) == bind['producerSha256'][name].lower()
             == audit.sha(Path(__file__).with_name(name)), 'Consumed smoke producer changed since execution')
    package, installed, profile = map(Path, (bind['package'], bind['installedRoot'], bind['profile']))
    need(proof.parent.name == 'SinglePlayer-20261224' and profile.name == 'Loop13-ShippingRehearsal-' + proof.name, 'Wrong isolated candidate profile namespace')
    compile_record = audit.json(proof / 'Installer-Compile.json')
    install_record = audit.json(proof / 'Installer-Install-Acceptance.json')
    ir = Path(bind['installerReview'])
    need(audit.sha(ir / 'Compile.json') == audit.sha(proof / 'Installer-Compile.json')
         and audit.sha(ir / 'Install-Acceptance.json') == audit.sha(proof / 'Installer-Install-Acceptance.json'), 'Archived installer proof differs')
    for record in (compile_record, install_record):
        need(record.get('passed') is True and record.get('sourceCommit') == expected_source_commit, 'No actual candidate installer acceptance')
        need(norm(record['installRoot']) == norm(installed), 'Installer target differs')
    need(norm(compile_record['package']) == norm(package) and install_record.get('observedExitCode') == 0
         and install_record.get('separateAppId') is True and install_record.get('primaryInstallationAndProfilesUnchanged') is True, 'Installer identity/exit/protection differs')
    release = audit.json(package / 'ReleaseBuild.json')
    need(release.get('sourceCommit') == expected_source_commit and release.get('configuration') == 'Shipping'
         and release.get('platform') == 'Win64' and release.get('version') == '0.04' and release.get('rehearsal') is False, 'Exact candidate release differs')
    before = audit.json(proof / 'Originals-Before.json')
    need(before['primaryIdentity'] == compile_record['protectedBefore']['primaryIdentity']
         and before['trees'] == compile_record['protectedBefore']['trees']
         and before['package'] == compile_record['payload'], 'Initial original/package snapshot differs from installer baseline')
    need(primary_identity() == before['primaryIdentity'], 'Actual primary registry identity changed')
    protected = {norm(x['root']): x for x in before['trees']}
    final_profiles = bind.get('protectedFinalCampaignProfiles', [])
    need(len(final_profiles) == 2 and len({norm(x) for x in final_profiles}) == 2
         and all(norm(x) in protected and protected[norm(x)]['exists'] is True for x in final_profiles), 'Both actual final campaign profiles were not protected')
    need(norm(profile) not in protected, 'Smoke uses a protected final/original profile')
    for key, pathkey, hashkey in [('primaryInstallerSha256', 'primaryInstaller', 'primaryInstallerSha256'),
                                  ('rehearsalInstallerSha256', 'installer', 'installerSha256')]:
        need(audit.sha(compile_record[pathkey]) == before[key].lower() == compile_record[hashkey].lower(), 'Installer bytes changed')
    need(before['rehearsalInstallerSha256'].lower() == install_record['installerSha256'].lower(), 'Installed installer hash binding differs')
    for record in [before['package'], before['installed'], *before['trees']]:
        audit.tree(record)
    need(norm(before['installed']['root']) == norm(installed), 'Installed census belongs elsewhere')
    payload = {x['relative'].replace('\\', '/').casefold(): x for x in compile_record['payload']['files']}
    install_files = {x['relative'].replace('\\', '/').casefold(): x for x in install_record['files']}
    current_files = {x['relative'].replace('\\', '/').casefold(): x for x in before['installed']['files']}
    need(payload == install_files and payload.keys() <= current_files.keys(), 'Installed payload census differs')
    for key, row in current_files.items():
        if key in payload:
            need(row == payload[key], 'Installed payload bytes differ')
        else:
            need(re.fullmatch(r'unins\d+\.(exe|dat|msg)', key) is not None, 'Unexpected installed file')
    native_hash = audit.sha(package / NATIVE)
    need(audit.sha(installed / NATIVE) == native_hash, 'Installed executable differs')
    previous_exit = None
    checkpoint_hash = None
    pids = []
    launch_records = set()
    results = []
    for mode, suffix in [('characterpath', 'mage-active-feather-fall'), ('characterreload', 'mage-restored-active-feather-fall')]:
        folder = proof / mode
        inv = audit.json(folder / 'Invocation.json')
        proc = audit.json(folder / 'ProcessExit.json')
        report = audit.json(folder / 'Acceptance.json')
        launch = audit.json(folder / 'LaunchRecord.json')
        need(norm(inv['launchRecord']) not in launch_records, 'Two phases reused one launch record')
        launch_records.add(norm(inv['launchRecord']))
        need(audit.sha(inv['launchRecord']) == audit.sha(folder / 'LaunchRecord.json'), 'Archived launch record differs')
        need(inv.get('mode') == mode and report.get('mode') == mode and report.get('passed') is True
             and report.get('failure') == '' and report.get('configuration') == 'Shipping', f'{mode}: native acceptance failed')
        need(report.get('used_startup_console_commands') is False and report.get('injected_advancement') is False, 'Injected progression/commands')
        need(report.get('class') == 2 and report.get('level') == 1 and report.get('map') == 'L30'
             and report.get('restored_checkpoint') is (mode == 'characterreload'), 'Normal named Mage arrival/reload differs')
        need(type(proc.get('observedExitCode')) is int and proc['observedExitCode'] == 0
             and type(inv.get('pid')) is int and inv['pid'] > 0 and proc.get('timedOut') is False and proc.get('forcedStop') is False
             and proc.get('nativeExited') is True and proc.get('pid') == inv.get('pid'), 'Native lifecycle incomplete/forced')
        start, end = utc(inv['startedUtc']), utc(proc['exitedUtc'])
        need(start <= end and (end - start).total_seconds() <= bind['timeoutSeconds'] + 15, 'Process chronology/bound differs')
        if previous_exit is not None:
            need(start >= previous_exit, 'Reload overlapped its first process')
        previous_exit = end
        pids.append(inv['pid'])
        need(norm(inv['profile']) == norm(profile), 'Wrong profile')
        args = inv['arguments']
        url = '/Game/Maps/WadTown' if mode == 'characterpath' else '/Game/Maps/L30?WadLoad=NativeWadCharacterReview'
        expected = [url, '-unattended', '-nosound', '-NoEOS', '-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback',
                    '-FixedSeed', '-WadReviewLogicalTownViewport', '-ResX=800', '-ResY=500',
                    f'-UserDir={profile}', f'-WadShippingRehearsal={mode}', '-RenderOffscreen', '-stdout', '-FullStdOutLogOutput',
                    f'-abslog={folder / "Native.log"}'] + launch['networkArguments']
        need(args == expected and not any('execcmds' in x.casefold() or x.casefold() == '-nullrhi' for x in args), 'Exact bounded offscreen launch args differ')
        need(norm(launch['sourceExecutable']) == norm(installed / NATIVE) and norm(launch['sourcePackageRoot']) == norm(installed)
             and norm(inv['installedSourceExecutable']) == norm(installed / NATIVE)
             and norm(inv['executable']) == norm(launch['executable']), 'Not actual installed-payload source/stable-runtime launch')
        stable_root = Path(launch['runtimePackageRoot'])
        expected_stable = Path(os.environ['LOCALAPPDATA']) / 'AAUnreal/ReviewRuntime/Windows'
        need(norm(stable_root) == norm(expected_stable), 'Wrong stable firewall runtime root')
        need(inv['sha256'].lower() == native_hash == launch['executableSha256'].lower()
             and audit.sha(launch['executable']) == native_hash, 'Staged executable bytes differ')
        archives = launch['archiveFiles']
        expected_archives = {k for k in payload if k.startswith('unrealaa/content/paks/')}
        actual_archives = set()
        for archive in archives:
            staged = Path(archive['Path'])
            relative = staged.relative_to(stable_root)
            key = relative.as_posix().casefold()
            need(key not in actual_archives and key in expected_archives, 'Duplicated/unexpected staged archive')
            actual_archives.add(key)
            digest = archive['Sha256'].lower()
            need(digest == payload[key]['sha256'].lower() and archive['Bytes'] == payload[key]['bytes']
                 and audit.sha(staged) == digest and audit.sha(installed / relative) == digest, 'Staged candidate archive differs')
        need(actual_archives == expected_archives and actual_archives, 'Staged archive census incomplete')
        after = audit.json(folder / 'Originals-After.json')
        need(after == before, 'Protected originals/payload/install changed across a phase')
        screenshot = folder / f'Review-{suffix}.png'
        audit.sha(screenshot)
        raw = screenshot.read_bytes()
        need(raw[:8] == b'\x89PNG\r\n\x1a\n' and raw[12:16] == b'IHDR'
             and struct.unpack_from('>II', raw, 16) == (800, 500), 'Expected real-renderer 800x500 screenshot missing/invalid')
        saved = folder / 'NativeWadCharacterReview.sav'
        digest = audit.sha(saved)
        identity = save_options(saved)
        if mode == 'characterpath':
            need(inv.get('checkpointBeforeSha256') is None, 'Initial smoke checkpoint was supplied')
            checkpoint_hash = digest
        else:
            need(inv.get('checkpointBeforeSha256', '').lower() == checkpoint_hash == digest, 'Original checkpoint changed in fresh-process reload')
        results.append({'mode': mode, 'pid': inv['pid'], 'checkpointSha256': digest, 'identity': identity,
                        'nativePassed': True, 'renderer': 'RenderOffscreen', 'normalExit': True})
    need(len(pids) == 2, 'Missing fresh-process launches')
    # PID reuse is possible: disjoint times, distinct native processes and launch records prove freshness.
    need(audit.sha(profile / 'Saved/SaveGames/NativeWadCharacterReview.sav') == checkpoint_hash, 'Current original character alias differs')
    end = audit.json(proof / 'ExecutionComplete.json')
    need(end.get('complete') is True and end.get('sourceCommit') == expected_source_commit and utc(end['finishedUtc']) >= previous_exit, 'No complete wrapper lifecycle')
    return {'passed': True, 'complete': True, 'sourceCommit': expected_source_commit, 'version': '0.04', 'cases': results,
            'protectedOriginalsUnchanged': True, 'sameInstalledReleasePayload': True,
            'originalCheckpointPreserved': True, 'freshProcessReloadVerified': True,
            'humanInteractiveUpgradeCertified': False, 'bootstrapShortcutCertified': False,
            'audioListeningCertified': False, 'freshCampaignClaim': False,
            'scope': bind['scope']}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('proof', type=Path)
    parser.add_argument('--expected-source-commit', required=True, help='Exact full 40-character source commit consumed by this candidate.')
    args = parser.parse_args()
    expected_source_commit = args.expected_source_commit.lower()
    need(re.fullmatch(r'[0-9a-f]{40}', expected_source_commit) is not None, 'Expected source commit must be a full 40-character hash')
    proof = args.proof.resolve(strict=True)
    output = proof / 'IndependentAcceptance.json'
    need(not output.exists(), 'Immutable independent acceptance already exists')
    audit = Audit()
    try:
        result = verify(audit, proof, expected_source_commit)
    except Exception as error:
        result = {'passed': False, 'complete': False, 'sourceCommit': expected_source_commit, 'error': str(error),
                  'humanInteractiveUpgradeCertified': False}
    producers = proof / 'SmokeProducers'
    producers.mkdir(exist_ok=False)
    for source in [Path(__file__), Path(__file__).with_name('run_candidate_installed_smoke.ps1')]:
        raw = source.read_bytes()
        with (producers / source.name).open('xb') as stream:
            stream.write(raw)
        audit.sha(source)
        audit.sha(producers / source.name)
    result['inputs'] = audit.inputs
    result['verifiedUtc'] = dt.datetime.now(dt.timezone.utc).isoformat()
    with output.open('x', encoding='utf-8') as stream:
        json.dump(result, stream, indent=2)
        stream.write('\n')
    print(json.dumps({k: v for k, v in result.items() if k != 'inputs'}, indent=2))
    return 0 if result['passed'] else 1


if __name__ == '__main__':
    sys.exit(main())
