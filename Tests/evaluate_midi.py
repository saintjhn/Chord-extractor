"""Compare aligned MIDI files in seconds. Use isolated bass tracks for bass diagnostics.
python -m pip install mir_eval==0.8.2 mido==1.3.3
python Tests/evaluate_midi.py reference.mid estimate.mid --bass
"""
import argparse
import json
from collections import defaultdict, deque

import mido
import numpy as np
from mir_eval import transcription


def read(path, bass):
    midi = mido.MidiFile(path)
    if bass:
        selected = [track for track in midi.tracks if track.name.lower() == "bass"]
        if len(selected) != 1:
            raise ValueError(f"{path}: expected one track named Bass")
        for track in midi.tracks:
            if track is not selected[0]:
                track[:] = [
                    mido.MetaMessage("text", time=msg.time)
                    if msg.type in ("note_on", "note_off") else msg for msg in track]
    active = defaultdict(deque)
    now = 0.
    notes = []
    for msg in midi:
        now += msg.time
        if msg.type not in ("note_on", "note_off"):
            continue
        key = msg.channel, msg.note
        if msg.type == "note_on" and msg.velocity:
            active[key].append(now)
        elif active[key]:
            start = active[key].popleft()
            if now <= start:
                raise ValueError("Nonpositive duration")
            notes.append((start, now, msg.note))
        else:
            raise ValueError("Unmatched note-off")
    if any(active.values()):
        raise ValueError("Missing note-off")
    return np.array(sorted(notes), dtype=float).reshape(-1, 3)


def compare(ref, est, bass=False):
    if not len(ref):
        raise ValueError("Empty reference")
    def parts(notes):
        return notes[:, :2], 440 * 2 ** ((notes[:, 2] - 69) / 12)
    args = (*parts(ref), *parts(est))
    pairs = transcription.match_notes(*args, offset_ratio=None) if len(est) else []
    delta = [1000 * (est[j, 0] - ref[i, 0]) for i, j in pairs]
    out = dict(reference=len(ref), estimated=len(est), matched=len(pairs),
               onset_pitch_f1_50ms=2*len(pairs)/(len(ref)+len(est)),
               onset_pitch_offset_f1=transcription.precision_recall_f1_overlap(*args)[2] if len(est) else 0,
               shift_ms=float(np.mean(delta)) if pairs else None,
               mae_ms=float(np.mean(np.abs(delta))) if pairs else None)
    if bass:
        # Match remaining monophonic attacks independently of pitch.
        for notes in (ref, est):
            if np.any(notes[1:, 0] < notes[:-1, 1]):
                raise ValueError("Overlapping bass notes")
        a, b = [np.delete(notes, [pair[k] for pair in pairs], axis=0)
                for k, notes in enumerate((ref, est))]
        other = transcription.match_note_onsets(a[:, :2], b[:, :2]) if len(a) and len(b) else []
        octaves = sum(int((a[i, 2]-b[j, 2]) % 12 == 0) for i, j in other)
        out.update(octave_errors=octaves, wrong_pitch_class=len(other)-octaves,
                   extra_attacks=len(b)-len(other), missing_attacks=len(a)-len(other))
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference")
    parser.add_argument("estimate")
    parser.add_argument("--bass", action="store_true", help="Compare monophonic Bass tracks")
    opts = parser.parse_args()
    print(json.dumps(compare(read(opts.reference, opts.bass), read(opts.estimate, opts.bass), opts.bass)))
