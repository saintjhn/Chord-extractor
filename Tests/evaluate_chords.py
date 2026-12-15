"""Score aligned Harte .lab annotations, including Billboard and Isophonics exports.
Install mir_eval==0.8.2. Each line contains start_seconds end_seconds chord.
"""
import argparse
import json

import mir_eval


def evaluate(reference, estimate):
    truth, labels = mir_eval.io.load_labeled_intervals(reference)
    prediction, guesses = mir_eval.io.load_labeled_intervals(estimate)
    if not len(truth) or not len(prediction):
        raise ValueError("Both annotations must contain intervals")
    for intervals in (truth, prediction):
        mir_eval.util.validate_intervals(intervals)
        if (intervals[1:, 0] != intervals[:-1, 1]).any():
            raise ValueError("Use contiguous intervals with explicit N for silence")
    scores = mir_eval.chord.evaluate(truth, labels, prediction, guesses)
    return {metric: scores[metric] for metric in
            ("root", "majmin", "majmin_inv", "sevenths", "sevenths_inv")}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference")
    parser.add_argument("estimate")
    args = parser.parse_args()
    print(json.dumps(evaluate(args.reference, args.estimate), allow_nan=False))
