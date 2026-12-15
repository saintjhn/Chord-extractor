"""Run the plugin classifier against a McGill Billboard directory with bothchroma.csv and full.lab."""
import argparse
import csv
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import numpy as np
from evaluate_chords import evaluate


def benchmark(folder, engine):
    with (folder / "bothchroma.csv").open() as source:
        rows = np.array([row[-25:] for row in csv.reader(source) if row], dtype=float)
    times = rows[:, 0]
    if len(times) < 2 or np.any(np.diff(times) <= 0) or not np.isfinite(rows).all():
        raise ValueError("Invalid chroma sequence")
    # NNLS BothChroma has bass and treble vectors beginning at A.
    bass, treble = np.roll(rows[:, 1:].reshape(-1, 2, 12), -3, axis=2).transpose(1,0,2)
    lines = []
    for low, high in zip(bass, treble):
        pitch = int(low.argmax()) if low.max() > 0 else -1
        lines.append(f"{pitch} " + " ".join(map(str, high)))
    result = subprocess.run([engine], input="\n".join(lines), text=True, capture_output=True, check=True)
    labels = result.stdout.splitlines()
    ends = np.append(times[1:], times[-1] + np.median(np.diff(times)))
    with TemporaryDirectory() as tmp:
        lab = Path(tmp) / "prediction.lab"
        with lab.open("w") as output:
            for start, end, label in zip(times, ends, labels, strict=True):
                print(start, end, label, file=output)
        return evaluate(str(folder / "full.lab"), str(lab))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("engine")
    args = parser.parse_args()
    print(json.dumps(benchmark(args.folder, args.engine)))
