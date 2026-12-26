"""Input/selection/result checks for verify_native_iteration.ps1; never launches Unreal."""
import argparse
import datetime as dt
import hashlib
import json
import re
from pathlib import Path

SOURCE = "Plugins/AmuletsAndArmorPort/Source"
MODULES = ("Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll",
           "Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginalTests.dll")


def sha(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def read(path):
    return json.loads(Path(path).read_text(encoding="utf-8-sig"))


def write(path, value):
    with Path(path).open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2)
        stream.write("\n")


def need(ok, message):
    if not ok:
        raise ValueError(message)


def selection(paths, full=False, expected=0):
    need(not full or not paths, "FullMilestone cannot also specify TestPath")
    paths = ["AAOriginal.WAD.*"] if full else list(dict.fromkeys(paths))
    need(bool(paths), "Specify explicit TestPath selections or FullMilestone")
    need(not full or expected > 0, "FullMilestone requires explicit ExpectedTests")
    filters = []
    for path in paths:
        need(bool(re.fullmatch(r"AAOriginal\.WAD(?:\.[A-Za-z0-9_-]+)+(?:\.\*|\*)?|AAOriginal\.WAD\.\*", path)), "Unsafe native test selection: " + path)
        need(full or path != "AAOriginal.WAD.*", "Use FullMilestone explicitly for the whole suite")
        filters.append("StartsWith:" + path[:-2] if path.endswith(".*") else "^" + path[:-1] if path.endswith("*") else "^" + path + "$")
    return dict(schema=1, fullMilestone=full, requested=paths, expectedTests=expected,
                nativeFilter="+".join(filters), scope="Full native unit/fixture milestone" if full else "Explicit selected native tests only")


def capture_inputs(root, snapshot_path):
    root, snapshot_path = Path(root).resolve(strict=True), Path(snapshot_path).resolve(strict=True)
    snapshot = read(snapshot_path)
    actual = {}
    for path in sorted((root / SOURCE).rglob("*")):
        need(not path.is_symlink() and not (hasattr(path, "is_junction") and path.is_junction()), "Reparse source path refused: " + str(path))
        if path.is_file():
            actual[path.relative_to(root).as_posix()] = sha(path)
    errors = []
    if not actual:
        errors.append("Plugin source census is empty")
    pins = snapshot.get("files", {})
    if set(actual) != set(pins):
        errors.append("Snapshot source census differs (all extensions required): missing=" + str(sorted(set(actual) - set(pins))) + "; extra=" + str(sorted(set(pins) - set(actual))))
    for name, pin in pins.items():
        if actual.get(name) != str(pin).lower():
            errors.append("Source hash differs: " + name)
    modules = {}
    if set(snapshot.get("modules", {})) != set(MODULES):
        errors.append("Snapshot must pin exactly the two actual Editor DLLs")
    for name in MODULES:
        path = root / name
        if path.is_file():
            modules[name] = sha(path)
        if modules.get(name) != str(snapshot.get("modules", {}).get(name, "")).lower():
            errors.append("Compiled module differs: " + name)
    build = snapshot.get("buildLog", {})
    build_path = Path(build.get("path", ""))
    if not build_path.is_file() or sha(build_path) != str(build.get("sha256", "")).lower():
        errors.append("Actual successful build-log pin is unavailable or differs")
    else:
        raw = build_path.read_bytes()
        text = raw.decode("utf-16" if raw.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig", errors="replace")
        if "Result: Succeeded" not in text and "BUILD SUCCESSFUL" not in text:
            errors.append("Pinned build log does not record a successful compile")
    return dict(schema=1, passed=not errors, checkedUtc=dt.datetime.now(dt.timezone.utc).isoformat(),
                sourceRoot=SOURCE, allSourceExtensionsChecked=True, sourceFiles=len(actual), modulesChecked=len(modules),
                sourceSnapshot=str(snapshot_path), sourceSnapshotSha256=sha(snapshot_path), snapshotHead=snapshot.get("head"),
                files=actual, modules=modules, buildLog=build, errors=errors)


def matches(path, requested):
    return any(path.startswith(value[:-1]) if value.endswith("*") else path == value for value in requested)


def check_log(text, selected):
    rows = [dict(result=m[0], name=m[1], path=m[2]) for m in re.findall(
        r"Test Completed\. Result=\{([^}]+)\}\s+Name=\{([^}]+)\}\s+Path=\{([^}]+)\}", text)]
    found = re.findall(r"Found (\d+) automation tests based on '([^']+)'", text, re.I)
    empty = re.findall(r"Automation Test Queue Empty (\d+) tests performed", text)
    errors = []
    if len(found) != 1 or found[0][1] != selected["nativeFilter"]:
        errors.append("Native discovery does not match the explicit requested filter")
    if len(empty) != 1 or int(empty[0]) != len(rows) or not rows:
        errors.append("Native queue completion count is absent, zero or inconsistent")
    if len(found) == 1 and int(found[0][0]) != len(rows):
        errors.append("Not every discovered native test completed")
    names = [row["path"] for row in rows]
    if len(names) != len(set(names)):
        errors.append("Duplicate native completion paths")
    if any(row["result"] != "Success" for row in rows):
        errors.append("One or more actual native test results are not Success")
    if any(not matches(name, selected["requested"]) for name in names):
        errors.append("An unrequested native test ran")
    for request in selected["requested"]:
        if not any(matches(name, [request]) for name in names):
            errors.append("Requested selection has no actual completed test: " + request)
    if selected["expectedTests"] and selected["expectedTests"] != len(rows):
        errors.append("Actual completed count differs from explicit ExpectedTests")
    if re.search(r"Fatal error:|Assertion failed:|Unhandled Exception", text, re.I):
        errors.append("Native log records a fatal/crash condition")
    return rows, errors


def results(log, selected, process, before, after):
    log_path = Path(log)
    log_bytes = log_path.read_bytes() if log_path.is_file() else None
    text = log_bytes.decode("utf-8-sig", errors="replace") if log_bytes is not None else ""
    log_hash = hashlib.sha256(log_bytes).hexdigest() if log_bytes is not None else None
    rows, errors = check_log(text, selected)
    if process.get("nativeLaunched") is not True or type(process.get("nativeExitCode")) is not int or process.get("nativeExitCode") != 0 or process.get("timedOut") is not False or process.get("forcedStop") is not False or process.get("nativeExited") is not True:
        errors.append("Native process did not exit normally within its bound")
    if process.get("historicalClassMatrixRestored") is not True:
        errors.append("Historical ClassMatrix preservation is not verified")
    if process.get("errors"):
        errors.extend(process["errors"])
    if before.get("passed") is not True or after.get("passed") is not True:
        errors.append("Before/after exact input validation did not pass")
    for field in ("sourceSnapshotSha256", "files", "modules", "buildLog"):
        if before.get(field) != after.get(field):
            errors.append("Pinned input changed during native run: " + field)
    unchanged = before.get("passed") is True and after.get("passed") is True and all(before.get(k) == after.get(k) for k in ("files", "modules", "sourceSnapshotSha256", "buildLog"))
    native_crash = bool(re.search(r"Fatal error:|Assertion failed:|Unhandled Exception", text, re.I))
    if native_crash:
        errors.append("Independent native crash scan refused acceptance")
    return dict(schema=1, passed=not errors, complete=not errors, fullMilestone=selected["fullMilestone"],
                scope=selected["scope"] + "; no earned/fresh campaign or rendered acceptance", requestedTests=selected["requested"],
                completedTests=rows, testsCompleted=len(rows), sourceFilesChecked=after.get("sourceFiles"), modulesChecked=after.get("modulesChecked"),
                sourceAndModulesUnchanged=unchanged,
                wallClockSeconds=process.get("wallClockSeconds"), simulatedSeconds=None, timeBasis="Measured process wall clock only; no simulated time inferred",
                nativeExitCode=process.get("nativeExitCode"), timedOut=process.get("timedOut"), logSha256=log_hash,
                log_sha256=log_hash,
                files=[dict(path=str(log_path.resolve()), sha256=log_hash)] if log_bytes is not None else [],
                sourceSnapshotSha256=before.get("sourceSnapshotSha256"),
                # Existing package producers consume the Journal receipt names.
                # These are observed aliases, never inferred from exit zero/count.
                native_exit_code=process.get("nativeExitCode"), native_crash=native_crash,
                tests_passed=sum(row["result"] == "Success" for row in rows),
                source_files_verified=after.get("sourceFiles") if unchanged else 0,
                source_snapshot_sha256=before.get("sourceSnapshotSha256"),
                module_hashes=dict(after.get("modules", {})) if unchanged else {}, errors=errors)


def self_test():
    import tempfile
    exact = selection(["AAOriginal.WAD.Campaign.One", "AAOriginal.WAD.Campaign.Two"])
    def log_for(paths, result="Success", count=None):
        n = len(paths) if count is None else count
        return "Found %d automation tests based on '%s'\n" % (n, exact["nativeFilter"]) + "\n".join("Test Completed. Result={%s} Name={x} Path={%s}" % (result, p) for p in paths) + "\nAutomation Test Queue Empty %d tests performed" % n
    paths = exact["requested"]
    need(not check_log(log_for(paths), exact)[1], "Exact union fixture")
    for bad in (log_for(paths, "Fail"), log_for(paths[:1]), log_for(paths + [paths[0]]), log_for(["AAOriginal.WAD.Other"]), log_for(paths).split("Automation Test Queue Empty")[0]):
        need(bool(check_log(bad, exact)[1]), "Semantic failure was accepted")
    need(selection(["AAOriginal.WAD.Campaign.*"])["nativeFilter"] == "StartsWith:AAOriginal.WAD.Campaign", "Prefix fixture")
    need(selection(["AAOriginal.WAD.Campaign.L12*"])["nativeFilter"] == "^AAOriginal.WAD.Campaign.L12", "Name-prefix fixture")
    need(selection([], True, 449)["nativeFilter"] == "StartsWith:AAOriginal.WAD", "Full fixture")
    for bad in (["AAOriginal.WAD.*"], ["AAOriginal.WAD.X;Quit"], []):
        try:
            selection(bad)
        except ValueError:
            pass
        else:
            raise ValueError("Unsafe/broad selection accepted")
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        source = root / SOURCE
        source.mkdir(parents=True)
        for name in ("a.cc", "b.inl", "c.cpp"):
            (source / name).write_text(name)
        for name in MODULES:
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(name.encode())
        build = root / "Build.log"
        build.write_text("Result: Succeeded")
        snap = dict(files={p.relative_to(root).as_posix(): sha(p) for p in source.iterdir()}, modules={p: sha(root / p) for p in MODULES}, buildLog=dict(path=str(build), sha256=sha(build)))
        sp = root / "snapshot.json"
        sp.write_text(json.dumps(snap))
        need(capture_inputs(root, sp)["passed"], "Exact input fixture")
        valid = capture_inputs(root, sp)
        log = root / "Native.log"
        log.write_text(log_for(paths, "Fail"))
        process = dict(nativeLaunched=True, nativeExitCode=0, nativeExited=True, timedOut=False, forcedStop=False, historicalClassMatrixRestored=True, errors=[], wallClockSeconds=1.25)
        need(not results(log, exact, process, valid, valid)["passed"], "Exit zero accepted failed native semantics")
        log.write_text(log_for(paths))
        need(results(log, exact, process, valid, valid)["passed"], "Successful actual named results fixture")
        del snap["files"][next(p for p in snap["files"] if p.endswith(".inl"))]
        sp.write_text(json.dumps(snap))
        need(not capture_inputs(root, sp)["passed"], "Filtered source census accepted")
        snap["files"] = {p.relative_to(root).as_posix(): sha(p) for p in source.iterdir()}
        sp.write_text(json.dumps(snap))
        (root / MODULES[0]).write_bytes(b"changed")
        need(not capture_inputs(root, sp)["passed"], "Changed DLL accepted")
    print("Native iteration parser/input fixtures passed; no native process launched.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("selection"); p.add_argument("--test-path", action="append", default=[]); p.add_argument("--full", action="store_true"); p.add_argument("--expected", type=int, default=0); p.add_argument("--output", required=True)
    p = sub.add_parser("inputs"); p.add_argument("--root", required=True); p.add_argument("--snapshot", required=True); p.add_argument("--output", required=True); p.add_argument("--manifest")
    p = sub.add_parser("results")
    for name in ("log", "selection", "process", "before", "after", "output"):
        p.add_argument("--" + name, required=True)
    sub.add_parser("self-test")
    args = parser.parse_args()
    if args.command == "self-test":
        self_test(); return
    if args.command == "selection":
        value = selection(args.test_path, args.full, args.expected)
    elif args.command == "inputs":
        value = capture_inputs(args.root, args.snapshot)
        if args.manifest and value["passed"]:
            write(args.manifest, dict(paths=[str((Path(args.root) / p).resolve()) for p in list(value["files"]) + list(value["modules"])] + [str(Path(args.snapshot).resolve())]))
    else:
        value = results(args.log, read(args.selection), read(args.process), read(args.before), read(args.after))
    write(args.output, value)
    if value.get("passed") is False:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
