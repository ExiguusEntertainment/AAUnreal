import argparse
import datetime
import gzip
import hashlib
import json
from pathlib import Path

root = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--package-only', action='store_true')
args = parser.parse_args()
candidate = Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC21')
package = candidate / 'Package-v0.04/Windows'
proof = root / 'ReviewArtifacts/SinglePlayer-20261217/RC21'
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
assert inputs['schema'] == 2 and inputs['candidate'] == 'RC21'
assert inputs['editorLabel'] == build_invocation['editorLabel']
assert inputs['fullRegressionTests'] == build_invocation['expectedRegressionCount'] and inputs['fullRegressionTests'] >= 437
assert inputs['earnedL12LinkedByExactFinalSnapshotAndModule'] is True
assert Path(inputs['earnedL12Verification']).resolve() == Path(build_invocation['requiredEarnedL12Verification']).resolve()
assert Path(inputs['fullRegressionVerification']).resolve() == Path(build_invocation['finalFullRegressionVerification']).resolve()
assert build_invocation['historicalSource88ProofsOnly'] is True
assert build_invocation['freshPaladin12AndPriest14All30AndReloadsStillRequired'] is True
assert inputs['historicalProofsClaimCurrentModuleCoverage'] is False
assert inputs['repairIncludesCommonPursuitQAHelper'] is True and inputs['map12OnlyChangeClaimed'] is False
assert inputs['freshCandidateCampaignsStillRequired'] is True and inputs['freshCandidateReloadsStillRequired'] is True
assert inputs['priorFailedFreshCampaignsRemainFailed'] is True
assert {row['name'] for row in inputs['requiredFinalFreshCampaigns']} == {'Paladin12', 'Priest14'}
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
l12 = json.loads((proof / 'RequiredEarnedL12-Acceptance.json').read_text(encoding='utf-8-sig'))
assert sha(proof / 'RequiredEarnedL12-Acceptance.json') == inputs['earnedL12AcceptanceSha256']
assert l12['sourceSnapshotSha256'] == inputs['sourceSnapshotSha256'] and l12['declaredEditorSnapshotLabel'] == inputs['editorLabel']
assert l12['recordedLoadedModuleSha256'] == inputs['moduleHashes']['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll']
assert l12['passed'] is True and l12['complete'] is True and l12['freshCampaignClaimed'] is False and l12['originalSavesPreserved'] is True
assert l12['sourceFailedPaladin11RemainsFailed'] is True and l12['nativeExitCode'] == 0
assert l12['sourceAlias'] == 'NativeWadCampaignL12Review' and l12['sourceAliasSha256'] == '54e7ac24f74aa0ad7c7ddf11ad303eeebb18924189a4eaf686c2c375e2213a8e'
assert l12['objectiveType'] == 955 and l12['objectiveConsumed'] is True and l12['rewardCopper'] == 5000 and l12['sourceRewardXP'] == 0
assert l12['final']['map'] == '/Game/Maps/WadTown' and l12['final']['class'] == 8 and l12['final']['health'] > 0
assert l12['final']['active_quest'] == -1 and l12['final']['result_quest'] == 3 and l12['final']['succeeded'] is True
for row in inputs['historicalSource88Proofs']:
    assert sha(proof / row['archive']) == row['sha256']
    assert row['sourceSnapshotSha256'] == sha(proof / 'HistoricalSource88-Snapshot.json')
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
acceptance_path = proof / 'BuildAcceptance.json'
acceptance = json.loads(acceptance_path.read_text(encoding='utf-8-sig'))
build_result = json.loads((proof / 'BuildResult.json').read_text(encoding='utf-8-sig'))
assert build_result['passed'] is False and acceptance['originalBuildResultPassed'] is False
assert build_result['failure'] == 'Final source/module/regression/earned inputs changed during release build.'
assert acceptance['passed'] is True and acceptance['complete'] is True
assert acceptance['basis'] == 'unchanged-source-post-build-editor-relink-full-regression'
assert acceptance['originalGateFailurePreserved'] is True and acceptance['originalGateRelabeledPassed'] is False
assert sha(proof / 'BuildResult.json') == acceptance['originalBuildResultSha256']
assert acceptance['sourceCommit'] == build_result['sourceCommit'] == metadata['sourceCommit']
assert acceptance['all432SourceHashesUnchanged'] is True and acceptance['sourceHeadUnchanged'] is True
assert acceptance['preBuildEditorLabel'] == inputs['editorLabel'] and acceptance['preBuildSnapshotSha256'] == inputs['sourceSnapshotSha256']
assert acceptance['preBuildModuleHashes'] == inputs['moduleHashes']
assert acceptance['earnedL12AcceptanceSha256'] == inputs['earnedL12AcceptanceSha256']
assert acceptance['earnedReplayOnRelinkedModulesPerformed'] is False and acceptance['earnedL12CurrentRelinkedModuleCoverageClaimed'] is False
assert acceptance['freshPaladin12AndPriest14All30AndReloadsStillRequired'] is True
assert acceptance['isolatedInstallerAndInstalledSmokeStillRequired'] is True
assert acceptance['fullBuildCookArchiveSuccessRecorded'] is True and acceptance['payloadFilesChecked'] == 33
assert Path(acceptance['packageRoot']).resolve() == package.resolve()
assert acceptance['payloadHashes'] == expected and acceptance['payloadManifestSha256'] == sha(package / 'SHA256SUMS.txt')
assert acceptance['releaseBuildSha256'] == sha(package / 'ReleaseBuild.json')
post_snapshot = json.loads((proof / acceptance['postBuildSnapshotArchive']).read_text(encoding='utf-8-sig'))
post_regression = json.loads((proof / acceptance['postBuildRegressionArchive']).read_text(encoding='utf-8-sig'))
assert sha(proof / acceptance['postBuildSnapshotArchive']) == acceptance['postBuildSnapshotSha256']
assert sha(proof / acceptance['postBuildRegressionArchive']) == acceptance['postBuildRegressionSha256']
assert post_snapshot['files'] == snapshot['files'] and len(post_snapshot['files']) == 432
assert {k: v.lower() for k, v in post_snapshot['modules'].items()} == acceptance['postBuildModuleHashes']
assert post_regression['passed'] is True and post_regression['complete'] is True and post_regression['native_exit_code'] == 0 and post_regression['native_crash'] is False
assert post_regression['tests_passed'] == acceptance['postBuildFullRegressionTests'] == 441
assert post_regression['source_snapshot_sha256'] == acceptance['postBuildSnapshotSha256']
assert {k: v.lower() for k, v in post_regression['module_hashes'].items()} == acceptance['postBuildModuleHashes']
assert sha(proof / 'BuildAcceptanceProducer.py') == acceptance['producerSha256']
for path, pin in acceptance['inputHashes'].items():
    assert sha(Path(path)) == pin, path
for rel, pin in post_snapshot['files'].items():
    assert sha(root / rel) == pin.lower(), rel
for rel, pin in acceptance['postBuildModuleHashes'].items():
    assert sha(root / rel) == pin, rel
if not args.package_only:
    assert Path(acceptance['installer']).resolve() == installer.resolve()
    assert acceptance['installerBytes'] == installer.stat().st_size and acceptance['installerSha256'] == installer_sha
    assert acceptance['executableSha256'] == sha(package / 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe')
    assert installer.with_suffix('.exe.sha256').read_text().split()[0].lower() == installer_sha
for name in ([] if args.package_only else ['Build.log', 'Prior-Build.log']):
    file = proof / name
    if file.exists():
        with (proof / (name + '.gz')).open('xb') as output:
            output.write(gzip.compress(file.read_bytes(), mtime=0))
result = {'passed': True, 'verifiedUtc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
          'releaseBuild': metadata, 'actualFinalEditorLabel': acceptance['postBuildEditorLabel'], 'preBuildEditorLabel': inputs['editorLabel'], 'preBuildFullRegressionCount': inputs['fullRegressionTests'], 'buildAcceptanceSha256': sha(acceptance_path), 'originalBuildResultPassed': False, 'originalGateFailurePreserved': True, 'earnedReplayOnRelinkedModulesPerformed': False, 'earnedL12CurrentRelinkedModuleCoverageClaimed': False, 'postBuildSnapshotSha256': acceptance['postBuildSnapshotSha256'], 'postBuildModuleHashes': acceptance['postBuildModuleHashes'], 'requiredEarnedL12Verification': inputs['earnedL12Verification'], 'earnedL12AcceptanceSha256': inputs['earnedL12AcceptanceSha256'], 'historicalSource88Proofs': inputs['historicalSource88Proofs'], 'historicalProofsClaimCurrentModuleCoverage': False, 'repairIncludesCommonPursuitQAHelper': True, 'map12OnlyChangeClaimed': False, 'freshCandidateReloadsStillRequired': True, 'requiredFinalFreshCampaigns': inputs['requiredFinalFreshCampaigns'], 'priorFailedFreshCampaignsRemainFailed': True, 'actualFullRegressionCount': acceptance['postBuildFullRegressionTests'], 'buildInputsSha256': sha(proof / 'BuildInputs.json'), 'freshClassCampaignsStillRequired': True, 'packageOnly': args.package_only, 'packageRoot': str(package), 'payloadFilesChecked': len(expected),
          'installer': str(installer), 'installerBytes': None if args.package_only else installer.stat().st_size, 'installerSha256': installer_sha,
          'executableSha256': sha(package / 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),
          'payloadHashes': expected, 'installed': False, 'published': False}
producer_path = proof / ('PayloadPreflightProducer.py' if args.package_only else 'PayloadVerificationProducer.py')
with producer_path.open('xb') as output:
    output.write(Path(__file__).read_bytes())
result['payloadVerifierProducerSha256'] = sha(producer_path)
with (proof / ('PayloadPreflight.json' if args.package_only else 'PayloadVerification.json')).open('x', encoding='utf-8') as output:
    json.dump(result, output, indent=2)
print(json.dumps({key: value for key, value in result.items() if key not in ['payloadHashes', 'releaseBuild']}, indent=2))
