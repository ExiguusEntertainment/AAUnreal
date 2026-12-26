"""Synthetic receipt/manifest validation only. Never launches Unreal, Git, or ISCC."""
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / 'prepare_native_candidate.ps1'
POWERSHELL = shutil.which('powershell.exe') or shutil.which('pwsh')
COMMIT = '1' * 40
MAPS = [30,301,531,31,22,25,20,60,64,65,34,151,152,153,231,75,10,12,51,52,41,44,74,73,72,32,71,70,61,40]
DEEP = ['final_alias_matches_continuous_witness','all_30_worlds_deep_equal','normal_result_dismissal_no_extra_reward','recorded_town_transactions_validated','recorded_retries_validated']

def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def write(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')

@unittest.skipUnless(POWERSHELL, 'PowerShell is required for read-only script validation')
class InstallerPreflightTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='aa_candidate_validation_')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.project = self.root / 'Project'
        self.output = self.root / 'Candidate'
        self.package = self.output / 'Package-v0.04/Windows'
        self.evidence = self.output / 'Verification'
        sources = {}
        for rel in ['Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/Fixture.cpp', 'Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/AAOriginalAPI.cc', 'Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/Angles.inl']:
            path = self.project / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'synthetic source fixture only\n')
            sources[rel] = sha(path)
        modules = {}
        for name in ['AAOriginal', 'AAOriginalTests']:
            rel = f'Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-{name}.dll'
            path = self.project / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'not a loadable module; validation fixture only\n')
            modules[rel] = sha(path)
        snapshot = {'head':COMMIT, 'files':sources, 'modules':modules}
        self.pre = self.evidence / 'PreBuildSourceSnapshot.json'
        self.post = self.root / 'PostSnapshot.json'
        write(self.pre, snapshot)
        write(self.post, snapshot)
        pre_reg = self.evidence / 'PreBuildRegression-Verification.json'
        self.post_reg = self.root / 'PostRegression.json'
        regression = {'passed':True,'complete':True,'native_exit_code':0,'native_crash':False,'tests_passed':449,'source_files_verified':len(sources),'module_hashes':modules}
        write(pre_reg, dict(regression, source_snapshot_sha256=sha(self.pre)))
        write(self.post_reg, dict(regression, source_snapshot_sha256=sha(self.post)))
        producer = self.evidence / 'PackageProducer.ps1'
        producer.write_bytes(SCRIPT.read_bytes())
        scoped = self.evidence / 'ScopedAcceptance-00.json'
        write(scoped, {'synthetic':True})
        release = {'version':'0.04','sourceCommit':COMMIT,'configuration':'Shipping','platform':'Win64','rehearsal':False}
        write(self.package / 'ReleaseBuild.json', release)
        for rel in ['UnrealAA.exe','UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe','Engine/Extras/Redist/en-us/vc_redist.x64.exe','UnrealAA/Content/Paks/global.ucas']:
            path = self.package / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'not executable; synthetic manifest fixture only\n')
        hashes = {p.relative_to(self.package).as_posix():sha(p) for p in sorted(self.package.rglob('*')) if p.is_file()}
        (self.package / 'SHA256SUMS.txt').write_text(''.join(f'{pin} *{rel}\n' for rel,pin in hashes.items()), encoding='ascii')
        payload = {'sourceCommit':COMMIT,'exe':hashes['UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'],'release_manifest_sha256':hashes['ReleaseBuild.json'],'archives':{'global.ucas':hashes['UnrealAA/Content/Paks/global.ucas']}}
        self.fresh = self.root / 'FreshPair.json'
        self.reload = self.root / 'ReloadAcceptance.json'
        fresh_rows, reload_rows = [], []
        for name, class_id in [('Priest',4),('Paladin',8)]:
            profile = self.root / 'Profiles' / name
            evidence = self.root / 'NativeEvidence' / (name + '.json')
            write(evidence, {'synthetic':True, 'class':name})
            saves = {}
            for slot in ['NativeWadLoop13ObservedFinal','NativeWadCampaignTown6Review']:
                path = profile / 'Saved/SaveGames' / (slot + '.sav')
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b'not a native save; validation fixture only\n')
                saves[slot] = {'path':str(path),'sha256':sha(path),'bytes':path.stat().st_size}
            native = [{'path':str(evidence),'sha256':sha(evidence)}]
            fresh_rows.append({'class':name,'class_id':class_id,'health':1,'maps_unique':MAPS,'profile':str(profile),'evidence':native,'final_saves':saves})
            reload_rows.append({'class':name,'class_id':class_id,'passed':True,'profile':str(profile),'worlds':[f'/Game/Maps/L{x}' for x in MAPS],'stable_player_options_equal':True,'original_final_aliases_unchanged':True,'native_deep_checks':DEEP,'evidence':native})
        self.fresh_data = {'passed':True,'scope':'fresh two-class Shipping campaign and coherent package only','payload':payload,'classes':fresh_rows}
        write(self.fresh, self.fresh_data)
        self.reload_data = {'passed':True,'scope':'Fresh two-class Shipping campaigns plus actual fresh-process final reloads only','payload':payload,'classes':reload_rows,'fresh_acceptance':{'sha256':sha(self.fresh)}}
        write(self.reload, self.reload_data)
        write(self.evidence / 'PackagePreparation.json', {'passed':True,'complete':True,'sourceCommit':COMMIT,'version':'0.04','packageRoot':str(self.package),'expectedTests':449,'payloadFiles':len(hashes),'payloadManifestSha256':sha(self.package / 'SHA256SUMS.txt'),'releaseBuildSha256':payload['release_manifest_sha256'],'executableSha256':payload['exe'],'payloadHashes':hashes,'sourceSnapshotSha256':sha(self.pre),'regressionVerificationSha256':sha(pre_reg),'producerSha256':sha(producer),'scopedAcceptances':[{'archive':scoped.name,'sha256':sha(scoped)}]})
        self.payload_count = len(hashes)

    def inventory(self):
        return {p.relative_to(self.root).as_posix():sha(p) for p in self.root.rglob('*') if p.is_file()}

    def invoke(self, validate_only=False):
        before = self.inventory()
        args = [POWERSHELL,'-NoProfile','-File',str(SCRIPT),'-Phase','Installer','-ProjectRoot',str(self.project),'-OutputRoot',str(self.output),'-ExpectedSourceCommit',COMMIT,'-PackageRoot',str(self.package),'-ExpectedTests','449','-ExpectedPayloadFiles',str(self.payload_count),'-FreshCampaignAcceptance',str(self.fresh),'-ReloadAcceptance',str(self.reload),'-PostBuildSourceSnapshot',str(self.post),'-PostBuildRegressionVerification',str(self.post_reg)]
        if validate_only:
            args.append('-ValidateOnly')
        result = subprocess.run(args, capture_output=True, text=True, timeout=30)
        self.assertEqual(before, self.inventory(), 'validation/rejection mutated fixture inputs or created outputs')
        self.assertFalse((self.output / 'Installer').exists())
        return result

    def reject(self, fragment):
        result = self.invoke()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(fragment, result.stdout + result.stderr)

    def native_iteration_receipts(self, full=True):
        """Use the real verifier API over synthetic log/input/process fixtures."""
        spec = importlib.util.spec_from_file_location('candidate_native_iteration', SCRIPT.with_name('verify_native_iteration.py'))
        iteration = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(iteration)
        build = self.project / 'FixtureBuild.log'
        build.write_text('Synthetic compile fixture only\nResult: Succeeded\n')
        selected = iteration.selection([], full=True, expected=449) if full else iteration.selection(['AAOriginal.WAD.Fixture.*'], expected=449)
        log = self.project / 'FixtureNative.log'
        log.write_text("Found 449 automation tests based on '%s'\n" % selected['nativeFilter'] +
                       ''.join('Test Completed. Result={Success} Name={synthetic} Path={AAOriginal.WAD.Fixture.Test%03d}\n' % i for i in range(449)) +
                       'Automation Test Queue Empty 449 tests performed\n')
        process = dict(nativeLaunched=True, nativeExited=True, nativeExitCode=0, timedOut=False,
                       forcedStop=False, historicalClassMatrixRestored=True, errors=[], wallClockSeconds=1.0)
        for snapshot, receipt in [(self.pre, self.evidence / 'PreBuildRegression-Verification.json'), (self.post, self.post_reg)]:
            value = json.loads(snapshot.read_text())
            value['buildLog'] = dict(path=str(build), sha256=sha(build))
            write(snapshot, value)
            before = iteration.capture_inputs(self.project, snapshot)
            after = iteration.capture_inputs(self.project, snapshot)
            self.assertTrue(before['passed'], before['errors'])
            result = iteration.results(log, selected, process, before, after)
            self.assertTrue(result['passed'], result['errors'])
            write(receipt, result)
        snapshot = json.loads(self.pre.read_text())
        scoped = self.evidence / 'ScopedAcceptance-00.json'
        write(scoped, dict(passed=True, complete=True, sourceSnapshotSha256=sha(self.pre),
                           recordedLoadedModuleSha256=snapshot['modules']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'],
                           fullRegressionVerificationSha256=sha(self.evidence / 'PreBuildRegression-Verification.json'), fullRegressionTests=449))
        prepared_path = self.evidence / 'PackagePreparation.json'
        prepared = json.loads(prepared_path.read_text())
        prepared.update(sourceSnapshotSha256=sha(self.pre), regressionVerificationSha256=sha(self.evidence / 'PreBuildRegression-Verification.json'))
        prepared['scopedAcceptances'][0]['sha256'] = sha(scoped)
        write(prepared_path, prepared)

    def invoke_package_preflight(self):
        before = self.inventory()
        output = self.root / 'NewPackageCandidate'
        result = subprocess.run([POWERSHELL, '-NoProfile', '-File', str(SCRIPT), '-Phase', 'Package',
                                 '-ProjectRoot', str(self.project), '-OutputRoot', str(output),
                                 '-ExpectedSourceCommit', COMMIT, '-SourceSnapshot', str(self.pre),
                                 '-RegressionVerification', str(self.evidence / 'PreBuildRegression-Verification.json'),
                                 '-ScopedAcceptance', str(self.evidence / 'ScopedAcceptance-00.json'), '-ExpectedTests', '449', '-ValidateOnly'],
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(before, self.inventory(), 'package validation mutated fixture inputs or outputs')
        self.assertFalse(output.exists())
        return result

    def test_real_full_iteration_receipt_to_package_preflight(self):
        self.native_iteration_receipts()
        result = self.invoke_package_preflight()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('Package preflight passed', result.stdout)

    def test_real_full_iteration_receipt_to_installer_preflight(self):
        self.native_iteration_receipts()
        result = self.invoke(validate_only=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('Installer preflight passed', result.stdout)

    def test_real_targeted_iteration_receipt_cannot_promote_package_or_installer(self):
        self.native_iteration_receipts(full=False)
        for result in [self.invoke_package_preflight(), self.invoke(validate_only=True)]:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('requires an actual full milestone', result.stdout + result.stderr)

    def test_missing_campaign_receipt_rejected_before_mutation(self):
        self.fresh.unlink()
        self.reject('Missing fresh two-class campaign acceptance')

    def test_failed_campaign_receipt_rejected_before_mutation(self):
        self.fresh_data['passed'] = False
        write(self.fresh, self.fresh_data)
        self.reject('Fresh two-class campaign acceptance must actually pass')

    def test_wrong_campaign_source_rejected_before_mutation(self):
        self.fresh_data['payload']['sourceCommit'] = '2' * 40
        write(self.fresh, self.fresh_data)
        self.reload_data['fresh_acceptance']['sha256'] = sha(self.fresh)
        write(self.reload, self.reload_data)
        self.reject('Campaign/reload payload source or executable differs')

    def test_wrong_campaign_executable_rejected_before_mutation(self):
        self.fresh_data['payload']['exe'] = '0' * 64
        write(self.fresh, self.fresh_data)
        self.reload_data['fresh_acceptance']['sha256'] = sha(self.fresh)
        write(self.reload, self.reload_data)
        self.reject('Campaign/reload payload source or executable differs')

    def test_wrong_reload_profile_rejected_before_mutation(self):
        self.reload_data['classes'][0]['profile'] = str(self.root / 'AnotherProfile')
        write(self.reload, self.reload_data)
        self.reject('Same-profile full native final reload differs')

    def test_missing_inl_from_snapshot_rejected_before_mutation(self):
        data = json.loads(self.post.read_text())
        data['files'].pop('Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/Angles.inl')
        write(self.post, data)
        reg = json.loads(self.post_reg.read_text())
        reg['source_snapshot_sha256'] = sha(self.post)
        reg['source_files_verified'] = len(data['files'])
        write(self.post_reg, reg)
        self.reject('Source snapshot must enumerate every plugin Source file')

    def test_wrong_postbuild_snapshot_commit_rejected_before_mutation(self):
        data = json.loads(self.post.read_text())
        data['head'] = '2' * 40
        write(self.post, data)
        reg = json.loads(self.post_reg.read_text())
        reg['source_snapshot_sha256'] = sha(self.post)
        write(self.post_reg, reg)
        self.reject('Full native source snapshot HEAD differs')

    def test_valid_synthetic_receipts_validate_without_tools_or_writes(self):
        result = self.invoke(validate_only=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('Installer preflight passed; no files written or tools launched.', result.stdout)

if __name__ == '__main__':
    unittest.main()
