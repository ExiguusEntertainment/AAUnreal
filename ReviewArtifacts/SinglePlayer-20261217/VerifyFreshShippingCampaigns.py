#!/usr/bin/env python3
"""Read-only final fresh Shipping campaign acceptance. No UE launches or save writes.

Usage: python verify_rc08_two_class_fresh.py PRIEST_EVIDENCE PALADIN_EVIDENCE
  --package-root WINDOWS_PACKAGE --output NEW_RESULT.json
Optional --priest-profile/--paladin-profile and --priest-launch-record/
--paladin-launch-record relocate original files. --quest-dir defaults to the
repository's original Exe/MAPDESC. --priest-exit/--paladin-exit select collected
runner-exit sidecars (default Campaign-exit.json in each evidence directory).
Exit sidecar (current runner schema): {phase:"Campaign",processId:<recorded PID>,
 observedExitCode:0,timedOut:false,forcedStop:false,finishedUtc:<ISO timestamp>,
 semanticAcceptancePending:true}. An independently collected old-runner sidecar
must use the same schema. semanticAcceptancePending is not treated as acceptance;
this verifier performs all semantic checks itself.
It must be collected from actual process/runner completion, never inferred from
the native passed flag. A completed Campaign-process.json with those same fields
can serve instead. Output is created exclusively only after every check passes.
Final reload, installation and publication are deliberately outside this scope.
"""
import argparse
import base64
import datetime as dt
import hashlib
import json
import re
import sys
from pathlib import Path

MAPS = {30,301,531,31,22,25,20,60,64,65,34,151,152,153,231,75,10,12,51,52,41,44,74,73,72,32,71,70,61,40}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def load(path):
    with Path(path).open(encoding="utf-8-sig") as stream:
        return json.load(stream)


def digest(path, algorithm="sha256"):
    h = hashlib.new(algorithm)
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def samehash(a, b):
    return isinstance(a, str) and isinstance(b, str) and a.lower() == b.lower()


def integer(value):
    return type(value) is int


def flag(obj, key, expected=True):
    require(type(obj.get(key)) is bool and obj[key] is expected, f"{key} must be boolean {expected}")


def leaf(value):
    return str(value).replace("\\", "/").rsplit("/", 1)[-1]


def timestamp(value):
    require(isinstance(value, str), "Missing UTC completion time")
    parsed = dt.datetime.fromisoformat(value.replace("Z", "+00:00"))
    require(parsed.tzinfo is not None, "Timestamp lacks timezone")
    return parsed


def rules(directory):
    result = []
    for q in range(7):
        path = directory / f"QUEST{q}.INI"
        text = path.read_text(encoding="latin1")
        fields = {}
        for key, value in re.findall(r"^\s*(\w+)\s*=\s*([^\r\n]*)", text, re.M):
            fields.setdefault(key.lower(), []).append(value.strip())
        def number(key):
            return int(fields[key][0])
        sequence = [int(x) for x in fields["mapnumber"]]
        require(len(sequence) == number("nummaps"), f"Source quest {q} map count")
        result.append(dict(gold=number("gold"), xp=number("experience"),
                           objective=number("questobj"), keep=fields["keepobj"][0].upper() == "TRUE",
                           maps=sequence, source_sha256=digest(path)))
    require(set(x for q in result for x in q["maps"]) == MAPS, "Original quest source differs from the required 30 maps")
    return result


def check_run(evidence, name, class_id, args, source_rules, package, package_meta, payload):
    invocation_path = evidence / "Invocation.json"
    invocation = load(invocation_path)
    flag(invocation, "initiallyEmpty")
    require(invocation.get("phase") == "Campaign" and invocation.get("configuration") == "Shipping", "Not a fresh Shipping Campaign invocation")
    require(invocation.get("characterClass") == name and invocation.get("maximumCampaignAttempts") == 1, "Class/attempt contract")
    require(samehash(invocation.get("executableSha256"), payload["exe"]), "Invocation executable differs from package")
    require(invocation.get("packageSourceCommit") == package_meta.get("sourceCommit") and
            invocation.get("sourceCommit") == package_meta.get("sourceCommit"), "Package source commit mismatch or unavailable")
    require(samehash(invocation.get("packageManifestSha256"), digest(package / "ReleaseBuild.json")), "Package manifest mismatch")
    recorded_archives = {leaf(x["Path"]): x["Hash"].lower() for x in invocation["archiveFiles"]}
    require(len(recorded_archives) == len(invocation["archiveFiles"]) and recorded_archives == payload["archives"], "Invocation archive set/hash mismatch")
    prefix = name.lower()
    profile = Path(getattr(args, prefix + "_profile") or invocation["profile"])
    process_path = evidence / "Campaign-process.json"
    process = load(process_path)
    launch_path = Path(getattr(args, prefix + "_launch_record") or process["launchRecord"])
    launch = load(launch_path)
    require(process.get("phase") == "Campaign" and integer(process.get("processId")), "Invalid process identity")
    require(samehash(process.get("launchExecutableSha256"), payload["exe"]) and samehash(launch.get("executableSha256"), payload["exe"]), "Launched executable identity mismatch")
    require(Path(process["launchExecutable"]).resolve() == Path(launch["executable"]).resolve(), "Process and staging executable paths disagree")
    launch_archives = {x["Name"]: x["Sha256"].lower() for x in launch["archiveFiles"]}
    require(len(launch_archives) == len(launch["archiveFiles"]) and launch_archives == payload["archives"], "Staged archive identity mismatch")
    options = process["launchArguments"]
    require("-WadShippingRehearsal=campaign" in options and "-WadReviewFireWand" in options and "-FixedSeed" in options, "Missing campaign/wand/seed launch contract")
    require(not any(re.search(r"(?i)(ExecCmds|WadItems|WadXP|WadLoad)=", x) for x in options), "Startup advancement/load/console option")
    require(("-WadReviewPaladin" in options) == (class_id == 8), "Actual class launch flag mismatch")
    require(any(x.lower().startswith("-userdir=") and Path(x.split("=", 1)[1]).resolve() == Path(invocation["profile"]).resolve() for x in options), "Invocation/launch profile mismatch")
    extra_files = []
    if invocation.get("logicalViewport") is True:
        logical_path = evidence / "Campaign-logical-viewport.json"
        logical = load(logical_path)
        for key in ("logical_viewport", "original_viewport_restored", "no_draw_path", "rendering_flag_restored"):
            flag(logical, key)
        flag(logical, "rendered_frame_proof", False)
        require(logical.get("rhi_initializations") == 0 and logical.get("ownership_checks", 0) > 0 and not logical.get("error"), "Logical viewport lifecycle failed")
        extra_files.append(logical_path)
    shipping_path = evidence / "Campaign-shipping.json"
    state_path = evidence / "Loop13-campaign-state.json"
    shipping, state = load(shipping_path), load(state_path)
    for k in ("passed", "route_driver_completed", "independent_observer_completed"):
        flag(shipping, k)
    for k in ("injected_advancement", "used_startup_console_commands"):
        flag(shipping, k, False)
    require(shipping.get("failure") == "" and shipping.get("mode") == "campaign" and shipping.get("configuration") == "Shipping" and shipping.get("class") == class_id, "Native Shipping identity/failure")
    require(str(shipping.get("map", "")).split("/")[-1] == "WadTown" and shipping.get("health", 0) > 0, "Final character is not alive in Town")
    for k in ("passed", "complete", "observer_performed_one_checkpoint_witness"):
        flag(state, k)
    require(state.get("error") == "" and state.get("schema") == 3 and state.get("character_class") == class_id, "Observer schema/class/error")
    require(state.get("initial_xp") == 0 and state.get("initial_level") == 1 and state.get("bootstrap_named_begin_loads") == 1, "Fresh initial/bootstrap state")
    maps, entries, returns = state["maps"], state["entries"], state["returns"]
    require(all(integer(x) for x in maps) and set(maps) == MAPS and len(entries) == len(maps), "Exact 30-map/entry coverage")
    successful, visits = set(), []
    for index, row in enumerate(returns):
        q = row["quest"]
        require(integer(q) and 0 <= q < 7 and row["run"] == index, "Run identity")
        rule = source_rules[q]
        flag(row, "succeeded", row["succeeded"])
        flag(row, "objective_owned_before_return", row["succeeded"])
        sequence = row["maps"]
        require(sequence and sequence == rule["maps"][rule["maps"].index(sequence[0]):] and row["last_map"] == sequence[-1], "Return is not a complete source quest suffix")
        for key in ("xp_before", "xp_after", "wallet_before", "wallet_after", "xp_reward", "gold_reward", "objective_count_before", "objective_count_after"):
            require(integer(row.get(key)) and row[key] >= 0, f"Invalid integer {key}")
        success = row["succeeded"]
        require(row["xp_reward"] == (rule["xp"] if success else 0) and row["gold_reward"] == (rule["gold"] if success else 0), "Reward differs from original quest")
        require(row["xp_after"] == row["xp_before"] + row["xp_reward"] and row["wallet_after"] == row["wallet_before"] + 100 * row["gold_reward"], "Earned return arithmetic")
        before = row["objective_count_before"]
        require(success == (rule["objective"] == 0 or before > 0), "Success/objective ownership")
        expected_after = before - (1 if success and rule["objective"] and not rule["keep"] else 0)
        require(row["objective_count_after"] == expected_after, "Source objective consumption")
        for map_id in sequence:
            entry = entries[len(visits)]
            require(entry["map"] == map_id and entry["run"] == index and entry["active_quest"] == q, "Per-run visit identity")
            visits.append(map_id)
        if success:
            successful.add(q)
    require(visits == maps and successful == set(range(7)) and returns[-1]["quest"] == 6 and returns[-1]["succeeded"] is True, "Seven quests/final return")
    ledger = state["town_transactions"]
    require(ledger["row_count"] == len(ledger["rows"]), "Incomplete transaction ledger")
    retry = state["retries"]
    flag(retry, "stopped", False)
    flag(retry, "recovering", False)
    defeats, events = state["observed_defeats"], retry["events"]
    require(len(defeats) == len(events) <= 3, "Bounded observed recovery count")
    for event, defeat in zip(events, defeats):
        flag(event, "revived"); flag(event, "recovered"); flag(defeat, "revived")
        require(all(event[k] == defeat[k] for k in ("quest", "run", "map")), "Recovery does not match observed defeat")
    witness = base64.b64decode(state["witness_base64"], validate=True)
    require(witness and samehash(hashlib.sha1(witness).hexdigest(), state["witness_sha1"]), "Embedded final witness hash")
    require(state.get("observed_final_slot") == "NativeWadLoop13ObservedFinal", "Unexpected witness slot")
    saves = {}
    for slot in ("NativeWadLoop13ObservedFinal", "NativeWadCampaignTown6Review"):
        path = profile / "Saved" / "SaveGames" / (slot + ".sav")
        require(path.is_file() and path.stat().st_size > 0, "Missing actual final save: " + str(path))
        if slot == "NativeWadLoop13ObservedFinal":
            require(path.read_bytes() == witness, "Actual observed final save differs from embedded witness")
        saves[slot] = {"path": str(path), "bytes": path.stat().st_size, "sha256": digest(path)}
    exit_path = getattr(args, prefix + "_exit")
    if exit_path:
        exit_path = Path(exit_path)
    else:
        exit_path = evidence / "Campaign-exit.json"
    completion = load(exit_path) if exit_path.is_file() else process
    require(completion.get("phase") == "Campaign" and completion.get("processId") == process["processId"], "Completion process identity")
    require(type(completion.get("observedExitCode")) is int and completion["observedExitCode"] == 0, "Missing actual successful observed process exit")
    flag(completion, "timedOut", False)
    flag(completion, "forcedStop", False)
    flag(completion, "semanticAcceptancePending")
    require(timestamp(completion.get("finishedUtc")) >= timestamp(process["startedUtc"]), "Invalid completion chronology")
    files = [invocation_path, process_path, launch_path, shipping_path, state_path] + extra_files
    if exit_path.is_file(): files.append(exit_path)
    return {"class": name, "class_id": class_id, "profile": str(profile), "finishedUtc": completion["finishedUtc"],
            "maps_unique": sorted(set(maps)), "visits": len(maps), "quest_runs": len(returns), "successful_quests": sorted(successful),
            "town_transactions": ledger["row_count"], "recoveries": len(events), "health": shipping["health"],
            "level": shipping["level"], "xp": shipping["xp"], "mana": shipping["mana"], "witness_sha1": state["witness_sha1"],
            "final_saves": saves, "checkoutCommit": invocation.get("checkoutCommit"),
            "evidence": [{"path": str(p), "sha256": digest(p)} for p in files]}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("priest_evidence", type=Path)
    parser.add_argument("paladin_evidence", type=Path)
    parser.add_argument("--package-root", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--quest-dir", type=Path, default=Path(__file__).resolve().parents[2] / "Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC")
    for prefix in ("priest", "paladin"):
        for option in ("profile", "launch-record", "exit"):
            parser.add_argument("--" + prefix + "-" + option, type=Path)
    args = parser.parse_args()
    require(not args.output.exists(), "Output already exists; acceptance output must be new")
    package = args.package_root
    metadata = load(package / "ReleaseBuild.json")
    require(re.fullmatch(r"[0-9a-fA-F]{40}", metadata.get("sourceCommit", "")), "Missing package source commit")
    exe = package / "UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe"
    archives = sorted((package / "UnrealAA/Content/Paks").iterdir())
    require(archives and all(p.is_file() for p in archives), "Missing/invalid packaged archives")
    payload = {"exe": digest(exe), "archives": {p.name: digest(p) for p in archives}, "sourceCommit": metadata["sourceCommit"], "release_manifest_sha256": digest(package / "ReleaseBuild.json")}
    source_rules = rules(args.quest_dir)
    outcomes = [check_run(args.priest_evidence, "Priest", 4, args, source_rules, package, metadata, payload),
                check_run(args.paladin_evidence, "Paladin", 8, args, source_rules, package, metadata, payload)]
    require(Path(outcomes[0]["profile"]).resolve() != Path(outcomes[1]["profile"]).resolve(), "Classes share a profile")
    result = {"schema": 1, "passed": True, "scope": "fresh two-class Shipping campaign and coherent package only", "createdUtc": dt.datetime.now(dt.timezone.utc).isoformat(),
              "payload": payload, "source_quest_sha256": [r["source_sha256"] for r in source_rules], "classes": outcomes,
              "not_verified": ["fresh-process final reload", "installer", "release publication", "exact indexed renderer"]}
    with args.output.open("x", encoding="utf-8") as stream:
        json.dump(result, stream, indent=2); stream.write("\n")
    print(str(args.output))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, TypeError, IndexError) as error:
        print("Acceptance rejected: " + str(error), file=sys.stderr)
        sys.exit(1)
