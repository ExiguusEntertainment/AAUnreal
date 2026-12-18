#!/usr/bin/env python3
"""Prepare-only until root confirms native completion; earned cache remainder.

No UE launches, profile writes, grants or fresh-campaign acceptance. Defaults are
fixed to CacheReturn01, its exact failed JournalReturn01 source and Editor63.
Acceptance and archives are exclusively new. --module permits an immutable copy
of the actual Editor63 DLL if the live DLL has since changed.
"""
import argparse
import datetime as dt
import gzip
import hashlib
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
BASE = ROOT / "ReviewArtifacts/SinglePlayer-20261217"
NAME = "EarnedPaladinL22CacheReturn02"
ALIAS = "NativeWadProgress_8FA38B134EB4D54A599CE29627505344_0002"
PIN = "a89889b6de2038542d4d9ce0051a9d68727ca4dfac4b5609f11d264cbc5a2dac"


def need(ok, message):
    if not ok:
        raise ValueError(message)


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def utc(value):
    result = dt.datetime.fromisoformat(value.replace("Z", "+00:00"))
    need(result.tzinfo is not None, "Missing timestamp timezone")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--evidence", type=Path, default=BASE / NAME)
    parser.add_argument("--prior", type=Path, default=BASE / "EarnedPaladinL22JournalReturn01")
    parser.add_argument("--source-snapshot", type=Path, default=BASE / "Editor63-SourceInputs.json")
    parser.add_argument("--module", type=Path, default=ROOT / "Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll")
    parser.add_argument("--log", type=Path, default=ROOT / f"Saved/Logs/SinglePlayer-20261217-{NAME}.log")
    args = parser.parse_args()
    proof, prior = args.evidence, args.prior
    need(proof.name == NAME and prior.name == "EarnedPaladinL22JournalReturn01", "Wrong earned remainder identities")
    output = proof / "Acceptance.json"
    need(not output.exists(), "Acceptance already exists")
    inv_path, exit_path = proof / "Invocation.json", proof / "ProcessExit.json"
    contract_path, failure_path = prior / "CacheAliasContract.json", prior / "FailureSummary.json"
    inv, process, contract, failure = read(inv_path), read(exit_path), read(contract_path), read(failure_path)
    snapshot = read(args.source_snapshot)
    need(failure.get("passed") is False and failure.get("complete") is False and failure.get("nativeSemanticFailure") is True, "Failed prior prefix must remain failed")
    module_hash = sha(args.module.read_bytes())
    need(module_hash == inv["moduleSha256"].lower() == snapshot["modules"]["AAOriginal"].lower(), "Actual module/Invocation/Editor63 identity mismatch")
    need(type(process.get("observedExitCode")) is int and process["observedExitCode"] == 0 and process.get("originalSavesPreserved") is True and process.get("timedOut") is False, "Native exit/protection/time contract failed")
    if "forcedStop" in process:
        need(process["forcedStop"] is False, "Remainder forcibly stopped")
    for key in ("pid", "processId"):
        if key in process:
            need(process[key] == inv["pid"], "Native exit identity mismatch")
    need(utc(process["finishedUtc"]) >= utc(inv["startedUtc"]), "Completion precedes launch")
    options = inv["arguments"]
    need(f"/Game/Maps/L22?WadLoad={ALIAS}" in options and "-WadReviewL22ExitCacheResume" in options and "-WadReviewPaladin" in options, "Wrong actual cache resume/class/alias flags")
    need("-RenderOffscreen" in options and not any(x.lower() == "-nullrhi" for x in options), "Actual pickup/return needs rendered viewport")
    need(any("AA.ExportNativeWadPortReview namedquestl22 " in x for x in options), "Wrong native remainder mode")
    need(not any(re.search(r"(?i)Wad(?:Items|XP)=", x) for x in options), "Injected advancement")
    profile = Path(inv["profile"])
    need(profile.name == f"Loop13-{NAME}-ShippingRehearsal", "Wrong isolated profile")
    rows = inv["originalSaveHashes"]
    need(rows and len({r["Path"].lower() for r in rows}) == len(rows), "Missing/duplicate original hash list")
    for row in rows:
        need(sha(Path(row["Path"]).read_bytes()) == row["Hash"].lower(), "Protected original changed: " + row["Path"])
    source = Path(contract["save"])
    need(source.name == ALIAS + ".sav" and contract["save_sha256"] == PIN and sha(source.read_bytes()) == PIN, "Original actual cache save mismatch")
    matched = [r for r in rows if Path(r["Path"]).resolve() == source.resolve()]
    need(len(matched) == 1 and matched[0]["Hash"].lower() == PIN, "Cache alias missing from protected originals")
    cloned = profile / "Saved/SaveGames" / (ALIAS + ".sav")
    need(sha(cloned.read_bytes()) == PIN, "Actually loaded cloned cache alias differs")
    need(contract["level_package"] == "/Game/Maps/L22" and contract["quest"]["active"] == 0, "Wrong actual saved quest/map")
    saved = contract["player_options"]
    need(all(saved[k] == v for k, v in {"WadHealth":"1575", "WadMana":"2582", "WadXP":"52717", "WadClass":"8", "WadDefeated":"0"}.items()), "Pinned saved vitals/class mismatch")
    need(len(contract["position"]) == 3 and all(abs(a-b) < 0.01 for a,b in zip(contract["position"], (-1904.3256694502775,2229.203535507587,13.14999970903682))), "Pinned earned cache pose mismatch")
    need({800,807,957}.issubset({r[0] for r in contract["owned_objects"]}), "Original actual saved Healing/Cure/Journal missing")
    # Link the cache contract back to already archived real failed-run bytes.
    archived = [r for r in failure["files"] if Path(r["source"]).name == ALIAS + ".sav"]
    need(len(archived) == 1 and archived[0]["sha256"].lower() == PIN, "Failed prior archive lacks exact cache alias")
    prior_archive = prior / archived[0]["archive"]
    need(sha(gzip.decompress(prior_archive.read_bytes())) == PIN, "Archived prior cache payload differs")
    raw = args.log.read_bytes(); text = raw.decode("utf-8-sig")
    need(not re.search(r"review failed|Fatal error|Unhandled Exception|Assertion failed|Campaign defeat at|Defeat recorded|defeated the player|player was defeated", text, re.I), "Native failure/fatal/player defeat present")
    resume = "Resumed actual earned Paladin L22 southern cache at point 126; HP 1575 MP 2582 XP 52717, ordinary rest/spell/return input only. Not fresh proof."
    exact_restore = "Resumed the actual earned named L22 checkpoint: XP52717, HP1575, MP2582, wallet116; no supplied state."
    marker = "Completed the original L22 spawn-to-town route, turned in the journal for ten gold, and saved the original town result."
    need(all(value in text for value in (resume, exact_restore, marker)), "Actual saved-vitals restoration/normal Town return missing")
    need(text.index(resume) < text.index(marker), "Town result predates actual cache restoration")
    finish = re.search(r"Loop9 named first quest complete: class8 level(\d+) XP(\d+) next(\d+), wallet(\d+), all five original maps and journal turn-in\.", text)
    need(finish and int(finish[1]) >= 3 and int(finish[2]) >= 52717 and int(finish[4]) == 1116, "Normal Paladin Q0 result does not match earned XP/wallet +10 gold")
    need(re.search(r"LogTemp: Display: Native WAD port review finished\s*$", text, re.M), "Missing actual native successful finish")
    town = profile / "Saved/SaveGames/NativeWadCampaignTown0Review.sav"
    need(town.is_file() and town.stat().st_size > 0, "Final normal Town alias missing")
    sources = [(source, ALIAS + ".sav.gz"), (town, town.name + ".gz"), (args.log, "NativeLog.log.gz"),
               (inv_path, "Invocation.json.gz"), (exit_path, "ProcessExit.json.gz"), (contract_path, "CacheAliasContract.json.gz"),
               (failure_path, "Prior-FailureSummary.json.gz"), (args.source_snapshot, "Editor63-SourceInputs.json.gz")]
    need(all(not (proof / name).exists() for _,name in sources), "Archive output already exists")
    files = []
    for path,name in sources:
        data = path.read_bytes(); compressed = gzip.compress(data, mtime=0)
        with (proof / name).open("xb") as stream:
            stream.write(compressed)
        files.append({"source":str(path),"archive":name,"bytes":len(data),"sha256":sha(data),"archiveSha256":sha(compressed)})
    result = {"schema":1,"passed":True,"complete":True,"name":NAME,
              "scope":"Actual earned southern-cache checkpoint remainder to normal Q0 Town return only; prior rendered attempts remain incomplete/failed. Not one uninterrupted run or fresh Shipping campaign.",
              "sourceAlias":ALIAS,"sourceAliasSha256":PIN,"sourceModuleSha256":module_hash,"sourceSnapshotSha256":sha(args.source_snapshot.read_bytes()),
              "sourceCheckoutCommit":inv["sourceCommit"],"snapshotCheckoutCommit":snapshot["head"],"originalSavesPreserved":True,"nativeExitCode":0,
              "restoredHealth":1575,"restoredMana":2582,"restoredXP":52717,"restoredWalletCopper":116,
              "finalLevel":int(finish[1]),"finalXP":int(finish[2]),"finalWalletCopper":int(finish[4]),"questRewardGold":10,
              "objectiveConsumptionProof":"Native Town-route checks owned Journal before travel, its single removal, exact saved quest0 success, and wallet-before +1000 before emitting completion; no separate consumption log is invented.",
              "markers":[resume,exact_restore,marker],"freshCampaignClaimed":False,"priorFailedPrefixAccepted":False,"files":files}
    with output.open("x",encoding="utf-8") as stream:
        json.dump(result,stream,indent=2);stream.write("\n")
    print(output)


if __name__ == "__main__":
    try:
        main()
    except (OSError,ValueError,KeyError,TypeError,EOFError) as error:
        print("Acceptance rejected: "+str(error),file=sys.stderr)
        sys.exit(1)
