"""Compare a Hybrid MIDI exported from a full Slakh mix with its rendered bass stem.
python Tests/slakh.py Track00001 hybrid.mid  (requires PyYAML and evaluate_midi dependencies)
"""
import argparse
import json
from pathlib import Path
import yaml
from evaluate_midi import read, compare


def bass_reference(folder):
    with (folder / "metadata.yaml").open() as source:
        metadata = yaml.safe_load(source)
    stems = [key for key, stem in metadata["stems"].items()
             if stem["inst_class"] == "Bass" and not stem["is_drum"]
             and stem["audio_rendered"] and stem["midi_saved"]]
    if len(stems) != 1:
        raise ValueError(f"Expected one rendered bass with MIDI, found {len(stems)}")
    stem = stems[0]
    if not stem.startswith("S") or not stem[1:].isdigit():
        raise ValueError("Invalid stem ID")
    return read(folder / "MIDI" / (stem + ".mid"), False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("estimate")
    args = parser.parse_args()
    print(json.dumps(compare(bass_reference(args.folder), read(args.estimate, True), True)))
