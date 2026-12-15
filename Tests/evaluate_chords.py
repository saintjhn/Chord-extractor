"""Score aligned Harte .lab annotations, including Billboard and Isophonics exports.
Install mir_eval==0.8.2. Each line contains start_seconds end_seconds chord.
"""
import argparse
import io
import numpy as np
import json

import mir_eval


def load_lab(path):
    with open(path, encoding="utf-8-sig") as source:
        data = "".join(line for line in source if line.strip())
    return mir_eval.io.load_labeled_intervals(io.StringIO(data))


def evaluate(reference, estimate):
    truth, labels = load_lab(reference)
    prediction, guesses = load_lab(estimate)
    if not len(truth) or not len(prediction):
        raise ValueError("Both annotations must contain intervals")
    for intervals in (truth, prediction):
        mir_eval.util.validate_intervals(intervals)
        if not np.allclose(intervals[1:, 0], intervals[:-1, 1], atol=1e-7, rtol=0):
            raise ValueError("Use contiguous intervals with explicit N for silence")
        intervals[1:, 0] = intervals[:-1, 1]
    scores = mir_eval.chord.evaluate(truth, labels, prediction, guesses)
    return {metric: scores[metric] for metric in
            ("root", "majmin", "majmin_inv", "sevenths", "sevenths_inv")}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference")
    parser.add_argument("estimate")
    args = parser.parse_args()
    print(json.dumps(evaluate(args.reference, args.estimate), allow_nan=False))
