#!/usr/bin/env python3
"""Check named OMNeT++ controls separately in the generated native fixture."""
import argparse
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--pass-case", nargs=2, action="append", default=[], metavar=("CONFIG", "MARKER"))
parser.add_argument("--fail-case", nargs=2, action="append", default=[], metavar=("CONFIG", "DIAGNOSTIC"))
args = parser.parse_args()
if not args.pass_case and not args.fail_case:
    parser.error("Provide at least one named control")
for status, cases in enumerate((args.pass_case, args.fail_case)):
    for config, text in cases:
        result = subprocess.run(
            ["ardora", "-u", "Cmdenv", "-n", ".", "-l", "../probe", "-c", config,
             "-r", "0", "omnetpp.ini", "_defaults.ini"],
            capture_output=True, text=True, timeout=30)
        expected = f"<!> Error: {text}" if status else text
        output = result.stdout + result.stderr
        if result.returncode != status or expected not in output:
            raise SystemExit(f"{config} expected exit {status} and {expected!r}, got {result.returncode}\n{output}")
