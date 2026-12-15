"""Run with python Tests/test_evaluate_midi.py after installing the evaluation dependencies."""
import numpy as np
from evaluate_midi import compare

ref = np.array([[0., .4, 42], [.5, .9, 44], [1., 1.4, 46], [2., 2.4, 42]])
est = np.array([[.02, .4, 42], [.5, .9, 56], [1., 1.4, 47], [3., 3.4, 42]])
score = compare(ref, est, True)
assert score["octave_errors"] == score["wrong_pitch_class"] == 1
assert score["extra_attacks"] == score["missing_attacks"] == 1
assert score["shift_ms"] == 20 and score["onset_pitch_f1_50ms"] == .25
assert compare(ref, ref[:0], True)["missing_attacks"] == 4
assert compare(ref, ref, True)["onset_pitch_offset_f1"] == 1
