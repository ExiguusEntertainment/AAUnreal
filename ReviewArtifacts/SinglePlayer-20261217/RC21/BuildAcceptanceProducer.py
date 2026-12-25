#!/usr/bin/env python3
"""Exclusive RC21 supplemental acceptance after build-time Editor relinking. Never rewrites the failed original gate."""
import datetime, hashlib, json, re, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
PROOF=ROOT/'ReviewArtifacts/SinglePlayer-20261217/RC21'
CANDIDATE=Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC21')
PACKAGE=CANDIDATE/'Package-v0.04/Windows'
SNAPSHOT=ROOT/'ReviewArtifacts/SinglePlayer-20261217/Editor94-SourceInputs.json'
REGRESSION=ROOT/'ReviewArtifacts/SinglePlayer-20261225/Journal94Regression01/Verification.json'
MODULE='Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'

def need(ok,message):
    if not ok: raise ValueError(message)

def sha(path):
    h=hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda:stream.read(8*1024*1024),b''):h.update(block)
    return h.hexdigest()

def read(path):return json.loads(path.read_text(encoding='utf-8-sig'))

def main():
    output=PROOF/'BuildAcceptance.json'
    records=[(SNAPSHOT,'PostBuildEditor94-Snapshot.json'),(REGRESSION,'PostBuildFullRegression-Verification.json'),(Path(__file__).resolve(),'BuildAcceptanceProducer.py')]
    need(not output.exists() and all(not(PROOF/name).exists() for _,name in records),'Exclusive supplemental outputs already exist')
    original_path=PROOF/'BuildResult.json';original=read(original_path)
    need(original.get('passed') is False and original.get('failure')=='Final source/module/regression/earned inputs changed during release build.', 'Only the observed failed post-build source/module gate can be reconciled')
    need(original.get('installed') is False and original.get('published') is False,'Original build disposition differs')
    invocation=read(PROOF/'BuildInvocation.json');inputs=read(PROOF/'BuildInputs.json');before=read(PROOF/'ChosenEditorSnapshot.json')
    source=invocation['sourceCommit']
    need(re.fullmatch('[0-9a-f]{40}',source) and original['sourceCommit']==source,'Invalid frozen original source identity')
    current_head=subprocess.check_output(['git','-C',str(ROOT),'rev-parse','HEAD'],text=True).strip()
    need(current_head==source,'Current source HEAD differs from actual frozen build invocation')
    need(sha(PROOF/'BuildInputs.json')==invocation['buildInputsSha256'] and inputs.get('passed') is True,'Original pre-build ledger binding failed')
    need(sha(PROOF/'ChosenEditorSnapshot.json')==inputs['sourceSnapshotSha256'],'Original snapshot binding failed')
    for row in inputs['inputs']:need(sha(PROOF/row['archive'])==row['sha256'],'Original input archive changed: '+row['archive'])
    for name,key in [('BuildProducer.ps1','producerSha256'),('InputGateProducer.py','inputGateSha256'),('Consumed-BuildWindowsRelease.ps1','builderSha256')]:
        need(sha(PROOF/name)==invocation[key],'Original producer changed: '+name)
    after=read(SNAPSHOT)
    need(after.get('head')==source,'Post-build snapshot HEAD differs from frozen build source')
    need(len(before['files'])==432 and after['files']==before['files'],'Post-build snapshot must retain all exact 432 original source hashes')
    for rel,pin in after['files'].items():
        path=(ROOT/rel).resolve();need(path.is_relative_to(ROOT.resolve()) and sha(path)==pin.lower(),'Actual source changed: '+rel)
    before_modules={k:v.lower() for k,v in before['modules'].items()};after_modules={k:v.lower() for k,v in after['modules'].items()}
    need(set(before_modules)==set(after_modules) and len(after_modules)==2 and MODULE in after_modules
         and any(x.endswith('UnrealEditor-AAOriginalTests.dll') for x in after_modules),'Unexpected post-build module set')
    changed=[rel for rel in after_modules if after_modules[rel]!=before_modules[rel]]
    need(len(changed)==2,'Narrow reconciliation requires exactly both relinked Editor DLLs and unchanged source')
    for rel,pin in after_modules.items():need(sha(ROOT/rel)==pin,'Post-build live module differs: '+rel)
    regression=read(REGRESSION)
    need(regression.get('passed') is True and regression.get('complete') is True and regression.get('native_exit_code')==0
         and regression.get('native_crash') is False and regression.get('tests_passed')==441
         and regression.get('source_snapshot_sha256')==sha(SNAPSHOT),'Post-build exact Editor94 full 441 native regressions must pass')
    need({k:v.lower() for k,v in regression['module_hashes'].items()}==after_modules,'Post-build full regressions do not bind both actual relinked DLLs')
    metadata=read(PACKAGE/'ReleaseBuild.json')
    need(metadata.get('sourceCommit')==source and metadata.get('version')=='0.04' and metadata.get('platform')=='Win64'
         and metadata.get('configuration')=='Shipping' and metadata.get('rehearsal') is False,'Completed primary Shipping release identity differs')
    log=PROOF/'Build.log';lograw=log.read_bytes();logtext=lograw.decode('utf-16' if lograw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-8-sig')
    need('BUILD SUCCESSFUL' in logtext and 'AutomationTool exiting with ExitCode=0 (Success)' in logtext
         and 'COOK COMMAND COMPLETED' in logtext and 'ARCHIVE COMMAND COMPLETED' in logtext,'Full BuildCookRun/cook/archive success is not recorded')
    expected={}
    for line in (PACKAGE/'SHA256SUMS.txt').read_text(encoding='utf-8-sig').splitlines():
        match=re.fullmatch(r'([0-9a-fA-F]{64}) \*(.+)',line);need(match is not None,'Invalid Shipping manifest row')
        rel=match[2].replace('\\','/');path=(PACKAGE/rel).resolve()
        need(path.is_relative_to(PACKAGE.resolve()) and rel not in expected and sha(path)==match[1].lower(),'Unsafe/duplicate/mismatched Shipping manifest row')
        expected[rel]=match[1].lower()
    need(len(expected)==33 and {p.relative_to(PACKAGE).as_posix() for p in PACKAGE.rglob('*') if p.is_file()}==set(expected)|{'SHA256SUMS.txt'},'Exact 33-file Shipping payload census differs')
    installer=CANDIDATE/'Installer/AmuletsAndArmor-Setup-v0.04.exe';installer_sha=sha(installer)
    need(installer.stat().st_size>0 and installer.with_suffix('.exe.sha256').read_text().split()[0].lower()==installer_sha,'Completed primary installer/sidecar bytes differ')
    l12=read(PROOF/'RequiredEarnedL12-Acceptance.json')
    need(l12.get('passed') is True and l12.get('complete') is True and l12.get('freshCampaignClaimed') is False
         and l12.get('sourceSnapshotSha256')==sha(PROOF/'ChosenEditorSnapshot.json')
         and l12.get('recordedLoadedModuleSha256')==before_modules[MODULE], 'Original earned acceptance must remain exactly bound to pre-build module/source')
    pins={str(path):sha(path) for path in [original_path,PROOF/'BuildInvocation.json',PROOF/'BuildInputs.json',PROOF/'ChosenEditorSnapshot.json',log,PACKAGE/'ReleaseBuild.json',PACKAGE/'SHA256SUMS.txt',installer,installer.with_suffix('.exe.sha256'),SNAPSHOT,REGRESSION,Path(__file__).resolve()]}
    for path,name in records:
        with (PROOF/name).open('xb') as stream:stream.write(path.read_bytes())
        need(sha(PROOF/name)==sha(path),'Supplemental archived bytes differ')
    need(all(sha(Path(path))==pin for path,pin in pins.items()),'Input bytes changed during reconciliation')
    need(subprocess.check_output(['git','-C',str(ROOT),'rev-parse','HEAD'],text=True).strip()==source,'Source HEAD changed during reconciliation')
    for rel,pin in after['files'].items():need(sha(ROOT/rel)==pin.lower(),'Source changed during reconciliation: '+rel)
    for rel,pin in after_modules.items():need(sha(ROOT/rel)==pin,'Module changed during reconciliation: '+rel)
    result={'schema':1,'passed':True,'complete':True,'candidate':'RC21','basis':'unchanged-source-post-build-editor-relink-full-regression',
            'createdUtc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'sourceCommit':source,'originalBuildResultPassed':False,
            'originalBuildResultSha256':sha(original_path),'originalGateFailurePreserved':True,'originalGateRelabeledPassed':False,
            'all432SourceHashesUnchanged':True,'sourceHeadUnchanged':True,'preBuildEditorLabel':inputs['editorLabel'],
            'preBuildSnapshotSha256':inputs['sourceSnapshotSha256'],'preBuildModuleHashes':before_modules,
            'postBuildEditorLabel':'Editor94','postBuildSnapshotArchive':'PostBuildEditor94-Snapshot.json','postBuildSnapshotSha256':sha(SNAPSHOT),
            'postBuildRegressionArchive':'PostBuildFullRegression-Verification.json','postBuildRegressionSha256':sha(REGRESSION),
            'postBuildModuleHashes':after_modules,'postBuildFullRegressionTests':441,'changedEditorModules':changed,
            'earnedL12AcceptanceSha256':inputs['earnedL12AcceptanceSha256'],'earnedL12Scope':'Exact pre-build Editor93 source/module proof; sources identical after relink.',
            'earnedReplayOnRelinkedModulesPerformed':False,'earnedL12CurrentRelinkedModuleCoverageClaimed':False,
            'fullBuildCookArchiveSuccessRecorded':True,'packageRoot':str(PACKAGE),'releaseBuildSha256':sha(PACKAGE/'ReleaseBuild.json'),
            'payloadManifestSha256':sha(PACKAGE/'SHA256SUMS.txt'),'payloadFilesChecked':33,'payloadHashes':expected,
            'installer':str(installer),'installerBytes':installer.stat().st_size,'installerSha256':installer_sha,
            'executableSha256':sha(PACKAGE/'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),
            'inputHashes':pins,'producerSha256':sha(Path(__file__).resolve()),'freshPaladin12AndPriest14All30AndReloadsStillRequired':True,
            'isolatedInstallerAndInstalledSmokeStillRequired':True,'installed':False,'published':False}
    with output.open('x',encoding='utf-8') as stream:json.dump(result,stream,indent=2);stream.write('\n')
    print(json.dumps({'passed':True,'acceptance':str(output),'sourceCommit':source,'originalBuildResultPassed':False,'postBuildTests':441}))
if __name__=='__main__':main()
