#!/usr/bin/env python3
"""Show the build errors, the failed tests and the measures found in log files as GitHub annotations.

Usage: ci_report_tests.py LOG...
Prints a table too, which goes to the summary page of the run when GITHUB_STEP_SUMMARY is set.
"""

import os
import re
import sys

MAX_LINES = 60  # of one annotation
MAX_ANNOTATIONS = 9  # GitHub shows 10 for each step

# not anchored: a test can leave an unfinished line before these
RUN = re.compile(r"\[ RUN      \] (\S+)")
END = re.compile(r"\[ +(OK|FAILED|SKIPPED) +\] ([^\s,]+)")
BUILD_ERROR = re.compile(r"\berror: |CMake Error|undefined reference|Undefined symbols|\bld: (?!warning)|collect2: ")
MEASURE = re.compile(r"\[ MEASURE +\] (.*)")


def annotate(title, lines, level="error"):
    if len(lines) > MAX_LINES:
        lines = lines[:MAX_LINES] + [f"... {len(lines) - MAX_LINES} more lines in the log"]
    text = "\n".join(lines).replace("%", "%25").replace("\r", "").replace("\n", "%0A")
    title = title.replace("%", "%25").replace(":", "%3A").replace(",", "%2C")
    print(f"::{level} title={title}::{text}")


def parse_tests(lines):
    """Return the passed test count, the skipped tests, and the output of each failed or unfinished test."""
    passed, skipped, failed = 0, [], []
    current, output = None, []
    for line in lines:
        run = RUN.search(line)
        if run:
            if current:
                failed.append((current + " crashed", output[-MAX_LINES:]))
            current, output = run.group(1), []
            continue
        if not current:
            continue
        end = END.search(line)
        if end and end.group(2) == current:
            if end.group(1) == "FAILED":
                failed.append((current, output))
            elif end.group(1) == "SKIPPED":
                skipped.append(current)
            else:
                passed += 1
            current = None
            continue
        if "[info]" not in line:
            output.append(line)
    if current:
        failed.append((current + " did not finish (crash or time limit)", output[-MAX_LINES:]))
    return passed, skipped, failed


def main(paths):
    rows = []
    annotations = []
    notes = []
    for path in paths:
        name = os.path.splitext(os.path.basename(path))[0]
        if not os.path.exists(path):
            rows.append(f"| {name} | did not run |")
            continue
        with open(path, encoding="utf-8", errors="replace") as log:
            lines = log.read().splitlines()
        if name.startswith("run_tests"):
            passed, skipped, failed = parse_tests(lines)
            notes += [found.group(1) for found in map(MEASURE.search, lines) if found]
            if not passed and not skipped and not failed:
                annotations.append((f"{name}: no test started", lines[-MAX_LINES:] or ["(no output)"]))
                rows.append(f"| {name} | no test started |")
                continue
            rows.append(f"| {name} | {passed} passed, {len(skipped)} skipped, {len(failed)} failed |")
            notes += [f"skipped: {test}" for test in skipped]
            annotations += [(f"{name}: {test}", output or ["(no output)"]) for test, output in failed]
        else:
            errors = []
            for number, line in enumerate(lines):
                if "CMake Error" in line:
                    errors += lines[number:number + 8]  # the reason comes after it
                elif BUILD_ERROR.search(line):
                    errors.append(line)
            rows.append(f"| {name} | {len(errors)} error lines |")
            if errors:
                annotations.append((f"{name}: {len(errors)} error lines", errors))

    shown, rest = annotations[:MAX_ANNOTATIONS], annotations[MAX_ANNOTATIONS:]
    for title, output in shown:
        annotate(title, output)
    if rest:
        lines = []
        for title, output in rest:
            lines.append(title)
            for number, line in enumerate(output):
                if ": Failure" in line:
                    lines += output[number:number + 8]
        annotate(f"{len(rest)} more failures", lines)

    table = "\n".join(["| Log | Result |", "|---|---|", *rows])
    print(table)
    annotate("Results", rows + notes, "notice")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as out:
            out.write(table + "\n")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main(sys.argv[1:])
