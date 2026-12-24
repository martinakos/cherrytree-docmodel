#!/usr/bin/env python3
"""Run a GoogleTest program; when a test crashes, go on with the tests after it.

Usage: ci_run_tests.py PROGRAM LOG
The output goes to LOG too. On macOS a crashed test runs once more in the debugger, to
have the place of the crash in the log. The exit code is 0 when every test passed.
"""

import os
import re
import subprocess
import sys

RUN = re.compile(r"\[ RUN      \] (\S+)")
END = re.compile(r"\[ +(OK|FAILED|SKIPPED) +\] ([^\s,]+)")
DEBUGGER_SECONDS = 120


def list_tests(program):
    out = subprocess.run([program, "--gtest_list_tests"], stdout=subprocess.PIPE, check=True).stdout
    tests, suite = [], None
    for line in out.decode("utf-8", "replace").splitlines():
        name = line.split("#")[0].rstrip()
        if line.startswith("  "):
            if suite:
                tests.append(suite + name.strip())
        else:
            suite = name if name.endswith(".") and " " not in name else None
    return tests


def only_tests(tests):
    # not an argument: on Windows the applications in the tests read the command line of the
    # process and refuse the options they do not know
    return dict(os.environ, GTEST_FILTER=":".join(tests))


def show_crash(program, test, write):
    command = ["lldb", "--batch", "-o", "run", "-k", "bt 45", "-k", "quit", "--", program]
    try:
        out = subprocess.run(command, env=only_tests([test]), stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             stdin=subprocess.DEVNULL, timeout=DEBUGGER_SECONDS, check=False).stdout
    except (OSError, subprocess.TimeoutExpired) as error:
        write(f"no backtrace: {error}\n")
        return
    for line in out.decode("utf-8", "replace").splitlines():
        if not RUN.search(line) and not END.search(line):
            write(line + "\n")


def main(program, log_path):
    program = os.path.abspath(program)
    if os.name == "nt" and not program.endswith(".exe"):
        program += ".exe"
    tests = list_tests(program)
    all_passed = bool(tests)
    with open(log_path, "w", encoding="utf-8") as log:

        def write(text):
            sys.stdout.write(text)
            sys.stdout.flush()
            log.write(text)
            log.flush()

        while tests:
            process = subprocess.Popen([program], env=only_tests(tests),
                                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            started, current = [], None
            for raw_line in process.stdout:
                line = raw_line.decode("utf-8", "replace").replace("\r\n", "\n")
                write(line)
                run, end = RUN.search(line), END.search(line)
                if run:
                    current = run.group(1)
                    started.append(current)
                elif end and end.group(2) == current:
                    current = None
            exit_code = process.wait()
            all_passed = all_passed and exit_code == 0
            if not current:
                if exit_code != 0:
                    write(f"exit code {exit_code}\n")
                break
            write(f"\n{current} crashed, exit code {exit_code}\n")
            if sys.platform == "darwin":
                show_crash(program, current, write)
            tests = [test for test in tests if test not in started]
    return 0 if all_passed else 1


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main(sys.argv[1], sys.argv[2]))
