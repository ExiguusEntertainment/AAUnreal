import argparse
import datetime
import gzip
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--postbuild-editor-label', required=True)
parser.add_argument('--postbuild-regression-verification', required=True, type=Path)
parser.add_argument('--expected-tests', required=True, type=int)
parser.add_argument('--package-only', action='store_true')
args = parser.parse_args()
candidate = Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC24')
package = candidate / 'Package-v0.04/Windows'
proof = root / 'ReviewArtifacts/SinglePlayer-20261217/RC24'
def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(8 * 1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()

build_invocation = json.loads((proof / 'BuildInvocation.json').read_text(encoding='utf-8-sig'))
inputs = json.loads((proof / 'BuildInputs.json').read_text(encoding='utf-8-sig'))
assert inputs['passed'] is True and inputs['finalFullRegressionRequired'] is True and inputs['earlierRegressionWaiverUsed'] is False
assert sha(proof / 'BuildInputs.json') == build_invocation['buildInputsSha256']
assert inputs['schema'] == 2 and inputs['candidate'] == 'RC24'
assert inputs['editorLabel'] == build_invocation['editorLabel']
assert inputs['fullRegressionTests'] == build_invocation['expectedRegressionCount'] and inputs['fullRegressionTests'] >= 444
assert Path(inputs['recoveryBodyVerification']).resolve() == Path(build_invocation['requiredRecoveryBodyVerification']).resolve()
assert build_invocation['historicalSource101ProofsOnly'] is True
assert Path(inputs['fullRegressionVerification']).resolve() == Path(build_invocation['finalFullRegressionVerification']).resolve()
assert build_invocation['historicalSource88ProofsOnly'] is True
assert build_invocation['freshPaladin15AndPriest16All30AndReloadsStillRequired'] is True
assert inputs['historicalProofsClaimCurrentModuleCoverage'] is False
assert inputs['historicalL12CurrentModuleCoverageClaimed'] is False and inputs['preBuildEvidenceOnly'] is True
assert inputs['postBuildRelinkSnapshotAndFullRegressionRequired'] is True
assert inputs['freshCandidateCampaignsStillRequired'] is True and inputs['freshCandidateReloadsStillRequired'] is True
assert inputs['priorFailedFreshCampaignsRemainFailed'] is True
assert {row['name'] for row in inputs['requiredFinalFreshCampaigns']} == {'Paladin15', 'Priest16'}
assert all(row['all30CurrentSourceMapsRequired'] is True and row['reloadRequired'] is True and row['status'] == 'pending' for row in inputs['requiredFinalFreshCampaigns'])
assert {row['name'] for row in inputs['historicalSource88Proofs']} == {'EarnedPaladinL44Footprint01', 'EarnedPaladinL73Headroom03'}
assert all(row['editorLabel'] == 'Editor88' and row['currentModuleCoverageClaimed'] is False for row in inputs['historicalSource88Proofs'])
for row in inputs['inputs']:
    assert sha(proof / row['archive']) == row['sha256'], row['archive']
assert sha(proof / 'BuildProducer.ps1') == build_invocation['producerSha256']
assert sha(proof / 'InputGateProducer.py') == build_invocation['inputGateSha256']
assert sha(proof / 'Consumed-BuildWindowsRelease.ps1') == build_invocation['builderSha256'] == inputs['builderSha256']
snapshot = json.loads((proof / 'ChosenEditorSnapshot.json').read_text(encoding='utf-8-sig'))
assert sha(proof / 'ChosenEditorSnapshot.json') == inputs['sourceSnapshotSha256']
assert {k: v.lower() for k, v in snapshot['modules'].items()} == inputs['moduleHashes']
regression = json.loads((proof / 'RequiredFullRegression-Verification.json').read_text(encoding='utf-8-sig'))
assert regression['passed'] is True and regression['complete'] is True and regression['native_exit_code'] == 0 and regression['native_crash'] is False
assert regression['tests_passed'] == inputs['fullRegressionTests'] and regression['source_snapshot_sha256'] == inputs['sourceSnapshotSha256']
assert {k: v.lower() for k, v in regression['module_hashes'].items()} == inputs['moduleHashes']
recovery = json.loads((proof / 'RequiredRecoveryBody-Acceptance.json').read_text(encoding='utf-8-sig'))
assert sha(proof / 'RequiredRecoveryBody-Acceptance.json') == inputs['recoveryBodyAcceptanceSha256']
assert recovery['schema'] == 1 and recovery['passed'] is True and recovery['complete'] is True
assert recovery['bodyOnly'] is True and recovery['coldSerializedState'] is True
assert recovery['originalRetryMemoryRestored'] is False and recovery['fullQuestAcceptanceClaimed'] is False
assert recovery['freshCampaignClaimed'] is False and recovery['sourceFailedPriest15RemainsFailed'] is True
assert recovery['originalSavesPreserved'] is True and recovery['nativeExitCode'] == 0
assert recovery['sourceAlias'] == 'NativeWadCampaignRecoveryReview'
assert recovery['sourceAliasSha256'] == 'e3bbc05fe934f88fc9fbfaafe424a90f184ce4443203d573a143a3bafa203821'
assert recovery['declaredEditorSnapshotLabel'] == inputs['editorLabel']
assert recovery['sourceSnapshotSha256'] == inputs['sourceSnapshotSha256']
assert recovery['recordedLoadedModuleSha256'] == inputs['moduleHashes']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll']
assert recovery['fullRegressionTests'] == inputs['fullRegressionTests']
assert recovery['fullRegressionVerificationSha256'] == sha(proof / 'RequiredFullRegression-Verification.json')
assert inputs['recoveryBodySchemaImplemented'] is True and inputs['recoveryBodyLinkedByExactPreBuildSnapshotAndModule'] is True
assert recovery['originalProfilesPreserved'] is True
assert recovery['stagedAlias'] == 'NativeWadL12RecoveryBodyReview' and recovery['stagedAliasSha256'] == recovery['sourceAliasSha256']
assert recovery['stagedAliasBytesEqualOriginal'] is True
assert recovery['scope'] == 'BODYONLY cold serialized L12 recovery body/corridor probe; no original retry memory, full quest or fresh campaign acceptance'
for flag in ('actualSwept1025BlockerObserved', 'pushCastObserved', 'pushManaSpendObserved', 'blockerDisplacementObserved',
             'firstLocalCorridorCleared', 'normalMovementObserved', 'dropsOwnershipPreserved', 'noSourceGrantsObserved',
             'noActorTeleportsObserved', 'noRegenCheatsObserved'):
    assert recovery[flag] is True, flag
for key in ('initial', 'final'):
    owner = recovery[key]
    assert owner['map'] == '/Game/Maps/L12' and owner['class'] == 4 and owner['slot'] == 0 and owner['name'] == 'Loop9 Priest?'
    assert owner['health'] > 0 and owner['active_quest'] == 3 and owner['result_quest'] == 2
    assert owner['xp'] == 319246 and owner['wallet'] == 0 and owner['bank'] == 0
assert sha(proof / 'RecoveryBody-StagingManifest.json') == recovery['stagingManifestSha256']
assert sha(proof / 'RecoveryBody-NativeReport.json') == recovery['nativeBodyReportSha256']
body_files = {row['archive']: row for row in recovery['files']}
for archive, name in [('VerifyProducer.py.gz', 'RecoveryBody-VerifyProducer.py'), ('AcceptanceSchema.json.gz', 'RecoveryBody-AcceptanceSchema.json'),
                      ('StagingManifest.json.gz', 'RecoveryBody-StagingManifest.json'), ('Evidence-RecoveryBody.json.gz', 'RecoveryBody-NativeReport.json')]:
    assert sha(proof / name) == body_files[archive]['sha256'], name
native_body = json.loads((proof / 'RecoveryBody-NativeReport.json').read_text(encoding='utf-8-sig'))
assert native_body['passed'] is True and native_body['complete'] is True and native_body['error'] == ''
assert native_body['source_slot'] == recovery['stagedAlias'] and native_body['map'] == 12
assert native_body['character_class'] == 4 and native_body['character_slot'] == 0
assert native_body['blocker_source_type'] == 1025 and native_body['blocker_tag'] == 'WAD Creature Thing 499'
assert native_body['initial_drops'] == native_body['final_drops'] == 32
for row in inputs['historicalSource88Proofs']:
    assert sha(proof / row['archive']) == row['sha256']
    assert row['sourceSnapshotSha256'] == sha(proof / 'HistoricalSource88-Snapshot.json')
assert inputs['historicalSource101ProofsClaimCurrentModuleCoverage'] is False
assert sha(proof / 'HistoricalSource101-Snapshot.json') == inputs['historicalSource101SnapshotSha256']
assert {row['name'] for row in inputs['historicalSource101Proofs']} == {'EarnedPaladinL73Landing02', 'EarnedPriestL51Retrace03'}
for row in inputs['historicalSource101Proofs']:
    assert row['editorLabel'] == 'Editor101' and row['currentModuleCoverageClaimed'] is False
    assert sha(proof / row['archive']) == row['sha256']
import re
assert re.fullmatch(r'Editor[1-9][0-9]*', args.postbuild_editor_label)
assert args.expected_tests >= 444 and args.expected_tests == inputs['fullRegressionTests']
post_snapshot_path = root / 'ReviewArtifacts/SinglePlayer-20261217' / (args.postbuild_editor_label + '-SourceInputs.json')
post_snapshot = json.loads(post_snapshot_path.read_text(encoding='utf-8-sig'))
post_regression = json.loads(args.postbuild_regression_verification.read_text(encoding='utf-8-sig'))
assert post_snapshot['files'] == snapshot['files']
source_prefix = 'Plugins/AmuletsAndArmorPort/Source/'
assert {path.relative_to(root).as_posix() for path in (root / source_prefix).rglob('*') if path.is_file()} == {rel for rel in snapshot['files'] if rel.startswith(source_prefix)}
assert set(post_snapshot['modules']) == set(snapshot['modules'])
for rel, pin in post_snapshot['files'].items():
    assert sha(root / rel) == pin.lower(), rel
for rel, pin in post_snapshot['modules'].items():
    assert sha(root / rel) == pin.lower(), rel
assert post_regression['passed'] is True and post_regression['complete'] is True
assert post_regression['native_exit_code'] == 0 and post_regression['native_crash'] is False
assert post_regression['tests_passed'] == args.expected_tests
assert post_regression['source_snapshot_sha256'] == sha(post_snapshot_path)
assert {k: v.lower() for k, v in post_regression['module_hashes'].items()} == {k: v.lower() for k, v in post_snapshot['modules'].items()}
assert sha(proof / 'HistoricalSource93-L12Pursuit03-Acceptance.json') == inputs['historicalSource93L12']['acceptanceSha256']
assert sha(proof / 'HistoricalSource93-Snapshot.json') == inputs['historicalSource93L12']['sourceSnapshotSha256']
assert inputs['historicalSource93L12']['currentModuleCoverageClaimed'] is False
assert inputs['historicalSource95L74']['currentModuleCoverageClaimed'] is False
assert sha(proof / 'HistoricalSource95-L74Door01-Acceptance.json') == inputs['historicalSource95L74']['acceptanceSha256']
assert sha(proof / 'HistoricalSource95-Snapshot.json') == inputs['historicalSource95L74']['sourceSnapshotSha256']
metadata = json.loads((package / 'ReleaseBuild.json').read_text(encoding='utf-8-sig'))
assert metadata['version'] == '0.04' and metadata['configuration'] == 'Shipping' and metadata['platform'] == 'Win64'
assert metadata['sourceCommit'] == json.loads((proof / 'BuildInvocation.json').read_text(encoding='utf-8-sig'))['sourceCommit'] and metadata['rehearsal'] is False
expected = {}
for row in (package / 'SHA256SUMS.txt').read_text().splitlines():
    digest, relative = row.split(' *', 1)
    file = (package / relative).resolve()
    assert file.is_relative_to(package.resolve()) and file.is_file()
    assert relative not in expected
    assert sha(file) == digest.lower(), relative
    expected[relative.replace('\\', '/')] = digest.lower()
actual = {str(file.relative_to(package)).replace('\\', '/') for file in package.rglob('*') if file.is_file()}
assert actual == set(expected) | {'SHA256SUMS.txt'}
installer = candidate / 'Installer/AmuletsAndArmor-Setup-v0.04.exe'
installer_sha = None if args.package_only else sha(installer)
if not args.package_only:
    build_result = json.loads((proof / 'BuildResult.json').read_text(encoding='utf-8-sig'))
    assert build_result['passed'] is True and build_result['sourceCommit'] == metadata['sourceCommit']
    assert build_result['buildCookInstallerOnly'] is True and build_result['unchangedPrebuildSourceHashesVerified'] is True
    assert build_result['postBuildEditorRelinkVerificationPending'] is True
    assert post_snapshot['head'] == metadata['sourceCommit']
    assert build_result['bytes'] == installer.stat().st_size and build_result['sha256'] == installer_sha
    assert installer.with_suffix('.exe.sha256').read_text().split()[0].lower() == installer_sha
for name in ([] if args.package_only else ['Build.log', 'Prior-Build.log']):
    file = proof / name
    if file.exists():
        with (proof / (name + '.gz')).open('xb') as output:
            output.write(gzip.compress(file.read_bytes(), mtime=0))
result = {'passed': True, 'verifiedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'releaseBuild': metadata, 'actualFinalEditorLabel': args.postbuild_editor_label, 'preBuildEditorLabel': inputs['editorLabel'], 'postBuildFullRegressionVerified': True, 'postBuildSourceSnapshotSha256': sha(post_snapshot_path), 'postBuildModuleHashes': post_snapshot['modules'], 'postBuildFullRegressionSha256': sha(args.postbuild_regression_verification), 'recoveryBodyPostBuildModuleCoverageClaimed': False, 'recoveryBodySchemaImplemented': True, 'recoveryBodyScope': 'Actual serialized state/module preflight only; no fresh campaign coverage claimed', 'requiredRecoveryBodyVerification': inputs['recoveryBodyVerification'], 'recoveryBodyAcceptanceSha256': inputs['recoveryBodyAcceptanceSha256'], 'historicalSource101Proofs': inputs['historicalSource101Proofs'], 'historicalSource101ProofsClaimCurrentModuleCoverage': False, 'historicalSource93L12': inputs['historicalSource93L12'], 'historicalSource95L74': inputs['historicalSource95L74'], 'historicalL12CurrentModuleCoverageClaimed': False, 'historicalSource88Proofs': inputs['historicalSource88Proofs'], 'historicalProofsClaimCurrentModuleCoverage': False, 'repairScope': inputs['repairScope'], 'freshCandidateReloadsStillRequired': True, 'requiredFinalFreshCampaigns': inputs['requiredFinalFreshCampaigns'], 'priorFailedFreshCampaignsRemainFailed': True, 'actualFullRegressionCount': args.expected_tests, 'buildInputsSha256': sha(proof / 'BuildInputs.json'), 'freshClassCampaignsStillRequired': True, 'packageOnly': args.package_only, 'packageRoot': str(package), 'payloadFilesChecked': len(expected),
          'installer': str(installer), 'installerBytes': None if args.package_only else installer.stat().st_size, 'installerSha256': installer_sha,
          'executableSha256': sha(package / 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),
          'payloadHashes': expected, 'installed': False, 'published': False}
if not args.package_only:
    for source, name in [(post_snapshot_path, 'PostBuildEditorSnapshot.json'), (args.postbuild_regression_verification, 'PostBuildFullRegression-Verification.json')]:
        with (proof / name).open('xb') as output:
            output.write(source.read_bytes())
        assert sha(proof / name) == sha(source)
    result['buildResultSha256'] = sha(proof / 'BuildResult.json')
producer_path = proof / ('PayloadPreflightProducer.py' if args.package_only else 'PayloadVerificationProducer.py')
with producer_path.open('xb') as output:
    output.write(Path(__file__).read_bytes())
result['payloadVerifierProducerSha256'] = sha(producer_path)
with (proof / ('PayloadPreflight.json' if args.package_only else 'PayloadVerification.json')).open('x', encoding='utf-8') as output:
    json.dump(result, output, indent=2)
print(json.dumps({key: value for key, value in result.items() if key not in ['payloadHashes', 'releaseBuild']}, indent=2))
