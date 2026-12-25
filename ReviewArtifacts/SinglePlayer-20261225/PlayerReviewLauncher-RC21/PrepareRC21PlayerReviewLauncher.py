#!/usr/bin/env python3
"""Generate a normal RC21 player launcher without launching game/installer; seal handoff exclusively."""
import datetime,hashlib,json,re,subprocess
from pathlib import Path
ROOT=Path('F:/lshields/UnrealAA/UnrealAA')
CANDIDATE=Path('M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC21')
PACKAGE=CANDIDATE/'Package-v0.04/Windows'
PROOF=ROOT/'ReviewArtifacts/SinglePlayer-20261225/PlayerReviewLauncher-RC21'
LAUNCHER=CANDIDATE/'PlayerReview/Play-v0.04.bat'
PROFILE=CANDIDATE/'PlayerReviewProfile'
BUILD_PROOF=ROOT/'ReviewArtifacts/SinglePlayer-20261217/RC21'
def need(ok,message):
    if not ok:raise ValueError(message)
def sha(path):
    digest=hashlib.sha256()
    with path.open('rb') as stream:
        for data in iter(lambda:stream.read(8*1024*1024),b''):digest.update(data)
    return digest.hexdigest()
def main():
    need(not PROOF.exists() and not LAUNCHER.exists() and not Path(str(LAUNCHER)+'.json').exists() and not PROFILE.exists(),'Exclusive RC21 review outputs/profile must be new')
    invocation_path=BUILD_PROOF/'BuildInvocation.json'
    verification_path=BUILD_PROOF/'PayloadVerification.json'
    invocation=json.loads(invocation_path.read_text(encoding='utf-8-sig'))
    verification=json.loads(verification_path.read_text(encoding='utf-8-sig'))
    source_commit=invocation['sourceCommit']
    need(re.fullmatch(r'[0-9a-f]{40}',source_commit) is not None,'Invalid actual RC21 build source HEAD')
    need(verification.get('passed') is True and verification.get('packageOnly') is False,
         'Completed full RC21 payload and installer verification is required; package preflight is insufficient')
    need(verification.get('installed') is False and verification.get('published') is False,'Unexpected RC21 verification disposition')
    need(verification['releaseBuild']['sourceCommit']==source_commit
         and Path(verification['packageRoot']).resolve()==PACKAGE.resolve()
         and verification['payloadFilesChecked']==33,'Actual RC21 verification/source/package binding differs')
    installer_bytes=verification['installerBytes'];installer_sha=verification['installerSha256']
    need(type(installer_bytes) is int and installer_bytes>0 and re.fullmatch(r'[0-9a-f]{64}',installer_sha) is not None,
         'Completed installer size/hash evidence is missing')
    receipt_pins={str(path):sha(path) for path in (invocation_path,verification_path)}
    manifest=PACKAGE/'SHA256SUMS.txt';manifest_pin=sha(manifest)
    expected={}
    for line in manifest.read_text(encoding='utf-8-sig').splitlines():
        match=re.fullmatch(r'([0-9a-fA-F]{64}) \*(.+)',line);need(match is not None,'Invalid payload manifest row')
        rel=match[2].replace('\\','/');need(rel not in expected and not rel.startswith('/') and '..' not in Path(rel).parts,'Unsafe/duplicate payload manifest name')
        expected[rel]=match[1].lower()
    need(len(expected)==33,'Unexpected sealed payload count')
    actual={p.relative_to(PACKAGE).as_posix() for p in PACKAGE.rglob('*') if p.is_file()}
    need(actual==set(expected)|{'SHA256SUMS.txt'},'Exact sealed payload file set differs')
    for rel,pin in expected.items():need(sha(PACKAGE/rel)==pin,'Pre-generation sealed payload differs: '+rel)
    release=json.loads((PACKAGE/'ReleaseBuild.json').read_text(encoding='utf-8-sig'))
    need(release['sourceCommit']==source_commit and release['version']=='0.04' and release['configuration']=='Shipping' and release['rehearsal'] is False,'RC21 release identity differs')
    need({key.replace('\\','/'):value.lower() for key,value in verification['payloadHashes'].items()}==expected,'Completed verification payload hash census differs')
    installer=CANDIDATE/'Installer/AmuletsAndArmor-Setup-v0.04.exe'
    need(Path(verification['installer']).resolve()==installer.resolve(),'Verified installer path differs')
    need(installer.stat().st_size==installer_bytes and sha(installer)==installer_sha,'Verified RC21 installer identity differs')
    generator=ROOT/'tools/release/CreatePlayerReviewLauncher.ps1';network=ROOT/'scripts/native_review_network_arguments.ps1'
    producer_pins={str(path):sha(path) for path in (Path(__file__),generator,network)}
    process=subprocess.run(['powershell.exe','-NoProfile','-File',str(generator),'-PackageRoot',str(PACKAGE),'-OutputPath',str(LAUNCHER),'-UserDir',str(PROFILE)],capture_output=True,text=True)
    need(process.returncode==0,'Launcher generator failed: '+process.stderr)
    sidecar=Path(str(LAUNCHER)+'.json');meta=json.loads(sidecar.read_text(encoding='utf-8-sig'));batch=LAUNCHER.read_text(encoding='utf-8-sig')
    need(meta['sourceCommit']==source_commit and meta['launcherSha256']==sha(LAUNCHER) and meta['generatorSha256']==producer_pins[str(generator)] and meta['networkArgumentsScriptSha256']==producer_pins[str(network)],'Generated metadata/hash binding differs')
    need(meta['normalVisibleGame'] is True and meta['defaultGameAudioEnabled'] is True and meta['audioMuteFlagsPresent'] is False and meta['humanReviewPending'] is True and meta['gameLaunched'] is False and not PROFILE.exists(),'Normal human review isolation/audio/pending state differs')
    forbidden=('nosound','unattended','nullrhi','benchmark','usefixedtimestep','execmds','execcmds','wadload=','waditems=','wadxp=','wadreview','testexit=')
    need(not any(flag in batch.lower() for flag in forbidden) and 'start "" /D' in batch,'Launcher contains automation/mute/advancement or lacks visible start')
    need(sha(manifest)==manifest_pin,'Sealed manifest changed')
    for rel,pin in expected.items():need(sha(PACKAGE/rel)==pin,'Post-generation sealed payload differs: '+rel)
    need({p.relative_to(PACKAGE).as_posix() for p in PACKAGE.rglob('*') if p.is_file()}==actual,'Post-generation payload file set changed')
    need(all(sha(Path(path))==pin for path,pin in producer_pins.items()),'A producer changed during generation')
    need(all(sha(Path(path))==pin for path,pin in receipt_pins.items()),'Build or completed payload verification changed during generation')
    need(installer.stat().st_size==installer_bytes and sha(installer)==installer_sha,'Verified installer changed during generation')
    PROOF.mkdir(parents=True,exist_ok=False)
    copies=[(invocation_path,'RC21-BuildInvocation.json'),(verification_path,'RC21-PayloadVerification.json'),(Path(__file__),'PrepareRC21PlayerReviewLauncher.py'),(generator,'Consumed-CreatePlayerReviewLauncher.ps1'),(network,'Consumed-native_review_network_arguments.ps1'),(LAUNCHER,'RC21-Play-v0.04.bat.txt'),(sidecar,'RC21-LauncherMetadata.json')]
    archives=[]
    for source,name in copies:
        data=source.read_bytes();target=PROOF/name
        with target.open('xb') as stream:stream.write(data)
        need(sha(target)==sha(source),'Handoff archive differs')
        archives.append({'source':str(source),'archive':name,'sha256':sha(target),'bytes':len(data)})
    record={'schema':1,'preparedUtc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'passed':True,'scope':'Normal RC21 launcher generation and sealed payload binding only. No game, Unreal test or installer launched; no human acceptance or publication claimed.','sourceCommit':source_commit,'packageRoot':str(PACKAGE),'launcher':str(LAUNCHER),'metadata':str(sidecar),'userDir':str(PROFILE),'humanProfileCreated':False,'gameLaunched':False,'defaultGameAudioEnabled':True,'humanReviewPending':True,'launchMustWaitForRootTests':True,'freshPaladin12AndPriest14All30AndReloadsStillRequired':True,'installed':False,'published':False,'sealedPayloadUnchanged':True,'payloadHashesChecked':len(expected),'exactPayloadFileSetVerified':True,'payloadManifestSha256':manifest_pin,'payloadHashes':[{'relative':rel,'sha256':pin} for rel,pin in sorted(expected.items())],'launcherSha256':sha(LAUNCHER),'metadataSha256':sha(sidecar),'installerSha256':installer_sha,'installerBytes':installer_bytes,'completedBuildReceiptHashes':receipt_pins,'producerHashes':producer_pins,'archives':archives}
    with (PROOF/'Handoff.json').open('x',encoding='utf-8') as stream:json.dump(record,stream,indent=2);stream.write('\n')
    print(json.dumps({'handoff':str(PROOF/'Handoff.json'),'launcher':str(LAUNCHER),'sha256':sha(LAUNCHER),'payloadHashesChecked':33,'gameLaunched':False,'humanReviewPending':True}))
if __name__=='__main__':main()
