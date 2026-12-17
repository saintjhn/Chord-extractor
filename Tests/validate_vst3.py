"""Run Steinberg Validator against both staged Windows bundles.
Usage: python Tests/validate_vst3.py path/to/validator.exe dist [--wine path/to/wine64]
"""
import argparse
from pathlib import Path
import re
import subprocess
import sys


def check(command, directory, argument, pattern):
    run = subprocess.run([*command, argument], cwd=directory, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True, errors="replace", timeout=120)
    results = re.findall(pattern, run.stdout)
    if run.returncode or len(results) != 1 or int(results[0][0]) == 0 or int(results[0][1]):
        print(f"{argument}: validation failed (exit {run.returncode})", file=sys.stderr)
        print(run.stdout, file=sys.stderr)
        return False
    print(f"{argument}: {results[0][0]} tests passed")
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("validator", type=Path)
    parser.add_argument("stage", type=Path)
    parser.add_argument("--wine", type=Path)
    args = parser.parse_args()
    command = [args.validator.resolve(strict=True)]
    if args.wine:
        command.insert(0, args.wine.resolve(strict=True))
    if not check(command, args.stage, "-selftest", r"Executed (\d+) Tests\.\s+(\d+) failed test"):
        return 1
    success = True
    for bundle in ("Chord Extractor.vst3", "Chord Extractor FX.vst3"):
        if not (args.stage / bundle / "Contents" / "x86_64-win" / bundle).is_file():
            raise FileNotFoundError(bundle)
        success &= check(command, args.stage, ".\\" + bundle,
                         r"Result: (\d+) tests passed, (\d+) tests failed")
    return 0 if success else 1


if __name__ == "__main__":
    sys.exit(main())
