"""Optional external benchmarks. See External.md for dependencies."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile


def run(*cmd, cwd):
    subprocess.run(cmd, check=True, cwd=cwd, stdout=sys.stderr)


def crema(audio, reference, folder):
    from evaluate_chords import evaluate
    jams = folder / "result.jams"
    run(sys.executable, "-m", "crema.analyze", audio, "-o", jams, cwd=folder)
    annotations = json.loads(jams.read_text(encoding="utf-8"))["annotations"]
    chords, = [a["data"] for a in annotations if a["namespace"] == "chord"]
    lab = folder / "estimate.lab"
    with lab.open("w", encoding="utf-8") as output:
        for item in chords:
            start = item["time"]
            print(start, start + item["duration"], item["value"], file=output)
    return evaluate(reference, lab)


def demucs(audio, reference, folder, measure, runtime, model):
    from evaluate_midi import compare, read
    run(sys.executable, "-m", "demucs", "-n", "htdemucs", "--two-stems", "bass",
        "--shifts", "0", "--filename", "{stem}.{ext}", "-o", folder, audio, cwd=folder)
    stem = folder / "htdemucs" / "bass.wav"
    run(measure, stem, "-", runtime, model, cwd=folder)
    return compare(read(reference, True), read(folder / "hybrid.mid", True), True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    methods = parser.add_subparsers(required=True)
    for method in (crema, demucs):
        sub = methods.add_parser(method.__name__)
        sub.set_defaults(method=method)
        for key in ["audio", "reference"] + (["measure", "runtime", "model"] if method == demucs else []):
            sub.add_argument(key, type=lambda s: Path(s).resolve(strict=True))
    args = vars(parser.parse_args())
    method = args.pop("method")
    with tempfile.TemporaryDirectory() as tmp:
        print(json.dumps(method(folder=Path(tmp), **args), allow_nan=False))
