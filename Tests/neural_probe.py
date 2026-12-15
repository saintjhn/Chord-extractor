"""Offline Basic Pitch feasibility test. Supply the official 0.4.0 wheel as data."""
import hashlib
import io
import sys
import time
import zipfile
from pathlib import Path

import numpy as np
import onnxruntime as ort

WHEEL = "738adb503aae7fdfc7d1e1511aa0ce35052315f260a19531ef4c356708425db0"
MODEL = "2c3c1d144bfa61ad236e92e169c13535c880469a12a047d4e73451f2c059a0ec"
N = 43844
RATE = 22050
CHORDS = [(48, 60, 64, 67), (45, 57, 60, 64), (41, 53, 57, 60), (43, 55, 59, 62, 65), ()]


def checked(data, expected):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError("Unexpected SHA-256")
    return data


def fixture(notes, dense, rng):
    t = np.arange(N) / RATE
    audio = np.zeros(N)
    if notes:
        for note in notes:
            phase = 2 * np.pi * 440 * 2 ** ((note - 69) / 12) * t
            audio += .085 * (np.sin(phase) + .35 * np.sin(2 * phase) + .15 * np.sin(3 * phase))
        if dense:
            audio += .3 * np.pad(audio[:-2646], (2646, 0))
            audio += .08 * rng.standard_normal(N) * np.exp(-50 * (t % .5))
        audio *= np.clip(np.minimum(t, N / RATE - t) * 100, 0, 1)
    return audio.astype("float32").reshape(1, N, 1)


def main(path):
    wheel = checked(Path(path).read_bytes(), WHEEL)
    with zipfile.ZipFile(io.BytesIO(wheel)) as archive:
        model = checked(archive.read("basic_pitch/saved_models/icassp_2022/nmp.onnx"), MODEL)
    options = ort.SessionOptions()
    options.intra_op_num_threads = 1
    session = ort.InferenceSession(model, options, providers=["CPUExecutionProvider"])
    print("ONNX Runtime", ort.__version__, "NumPy", np.__version__)
    rng = np.random.default_rng(42)
    for dense in (False, True):
        matches = predicted = expected = exact = 0
        elapsed = 0.
        for notes in CHORDS:
            x = fixture(notes, dense, rng)
            start = time.perf_counter()
            y, = session.run(["StatefulPartitionedCall:1"], {"serving_default_input_2:0": x})
            elapsed += time.perf_counter() - start
            if y.shape != (1, 172, 88) or not np.isfinite(y).all():
                raise RuntimeError("Invalid note output")
            found = set((np.flatnonzero(np.median(y[0, 43:129], axis=0) >= .3) + 21).tolist())
            print(notes, sorted(found))
            matches += len(found.intersection(notes))
            predicted += len(found)
            expected += len(notes)
            exact += found == set(notes)
            if not notes and found:
                raise RuntimeError("False positives during silence")
        if not matches:
            raise RuntimeError("No matching pitches")
        print("dense", dense, "correct", matches, "predicted", predicted,
              "expected", expected, "exact windows", exact, "inference seconds", round(elapsed, 3))


if __name__ == "__main__":
    main(sys.argv[1])
