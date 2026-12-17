#!/usr/bin/env python3
"""Summarize one explicit native automation log; exit status alone is never proof."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import sys


def summarize(log_path: Path, expected: int):
    raw = log_path.read_bytes()
    text = raw.decode("utf-8-sig", errors="replace")
    completed = list(re.finditer(
        r"LogAutomationController:\s*(?:(?:Display|Error|Warning):\s*)?"
        r"Test Completed\. Result=\{([^}]+)\} Name=\{([^}]+)\} Path=\{([^}]+)\}", text))
    started = re.findall(r"Test Started\. Name=\{[^}]+\} Path=\{([^}]+)\}", text)
    queues = list(re.finditer(r"LogAutomationCommandLine:\s*Display:\s*"
                             r"\.\.\.Automation Test Queue Empty (\d+) tests performed\.", text))
    tests = [{"result": m[1], "name": m[2], "path": m[3]} for m in completed]
    successes = sum(t["result"] == "Success" for t in tests)
    failures = len(tests) - successes
    paths = [t["path"] for t in tests]
    crash = bool(re.search(r"(?:LogWindows:\s*Error:\s*(?:Fatal error|Unhandled Exception)|"
                           r"LogCore:\s*Error:\s*appError called|"
                           r"LogOutputDevice:\s*Error:\s*=== Critical error)", text, re.I))
    problems = []
    if len(queues) != 1 or int(queues[0][1]) != expected:
        problems.append(f"Expected one real Queue Empty marker for {expected} tests")
    if len(tests) != expected:
        problems.append(f"Expected {expected} Test Completed events; found {len(tests)}")
    if len(set(paths)) != len(paths):
        problems.append("Duplicate Test Completed paths")
    if len(started) != expected or sorted(started) != sorted(paths):
        problems.append("Test Started and Test Completed ownership do not match")
    if any(not p.startswith("AAOriginal.WAD.") for p in paths):
        problems.append("Unexpected test namespace in this AAOriginal.WAD run")
    if queues and completed and completed[-1].end() > queues[0].start():
        problems.append("Test completion appears after the queue-empty witness")
    if failures:
        problems.append(f"Found {failures} non-success test completions")
    if crash:
        problems.append("Native crash marker present")
    if log_path.read_bytes() != raw:
        problems.append("Log changed during evidence inspection")
    report = {"complete": not problems, "passed": not problems,
              "success": successes, "failure": failures, "native_crash": crash,
              "log_sha256": hashlib.sha256(raw).hexdigest(), "tests": tests}
    return report, problems


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--expected-count", type=int, required=True)
    args = parser.parse_args()
    if args.expected_count < 1:
        parser.error("--expected-count must be positive")
    report, problems = summarize(args.log.resolve(strict=True), args.expected_count)
    if problems:
        print(json.dumps({"accepted": False, "problems": problems,
                          "success": report["success"], "failure": report["failure"],
                          "log_sha256": report["log_sha256"]}, indent=2), file=sys.stderr)
        return 1  # Never publish a successful-looking artifact for an incomplete run.
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if args.output.exists():
        parser.error("Output already exists; evidence is immutable. Choose a new explicit artifact path.")
    with args.output.open("x", encoding="utf-8", newline="\n") as target:
        json.dump(report, target, indent=2)
        target.write("\n")
    print(json.dumps({"accepted": True, "output": str(args.output),
                      "success": report["success"], "log_sha256": report["log_sha256"]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
