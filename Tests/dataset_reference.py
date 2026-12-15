"""Read local references without downloading audio.

Supply DATASET DIRECTORY TRACK. Use a relative path without the extension
for Isophonics .lab and MusicBrainz recording .json. MedleyDB reads
TRACK_METADATA.yaml (PyYAML) and resolves audio under AUDIO_ROOT/TRACK.
MusicBrainz and MedleyDB emit JSON, never inferred chord labels.
GuitarSet reads annotation/TRACK.jams. Billboard requires mirdata.
Chord sources emit Harte intervals for evaluate_chords.py.
"""
import argparse
import json
from pathlib import Path


def recording(path):
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    return {"mbid": data["id"], "title": data["title"],
            "length_ms": data.get("length"),
            "artist": "".join((c.get("name") or c["artist"]["name"])
                              + c.get("joinphrase", "")
                              for c in data.get("artist-credit", []))}


def medley(directory, track, audio_root=None):
    import yaml
    name = track + "_METADATA.yaml"
    path = next((p for p in (directory / name, directory / track / name,
                            directory / "Metadata" / name) if p.is_file()), directory / name)
    data = yaml.safe_load(path.read_text(encoding="utf-8-sig"))
    if audio_root:
        folder = audio_root / track
    elif (path.parent / data["mix_filename"]).is_file():
        folder = path.parent
    else:
        folder = directory / track
    mix = folder / data["mix_filename"]
    bass = []
    for stem in data["stems"].values():
        instruments = stem.get("instrument", [])
        if isinstance(instruments, str):
            instruments = [instruments]
        if stem.get("component") == "bass" or any(
                i in {"electric bass", "double bass", "acoustic bass", "synthesizer bass",
                      "bass guitar", "bass synth", "synth bass"} for i in instruments):
            bass.append(folder / data["stem_dir"] / stem["filename"])
    return {"track": track, "title": data.get("title"), "artist": data.get("artist"),
            "genre": data.get("genre"), "mix": str(mix), "bass_stems": list(map(str, bass)),
            "missing_audio": [str(p) for p in [mix, *bass] if not p.is_file()]}


def intervals(dataset, directory, track, leadsheet=False):
    if dataset == "isophonics":
        path = directory / (track + ".lab")
        for line in path.read_text(encoding="utf-8-sig").splitlines():
            if line.strip():
                start, end, label = line.split()
                yield float(start), float(end), label
        return
    if dataset == "guitarset":
        path = directory / "annotation" / (track + ".jams")
        if not path.exists():
            path = directory / (track + ".jams")
        annotations = json.loads(path.read_text(encoding="utf-8"))["annotations"]
        chords = [a for a in annotations if a["namespace"] == "chord"]
        # GuitarSet stores leadsheet first and inferred performance second.
        index = 0 if leadsheet else 1
        if len(chords) <= index:
            raise ValueError(f"Missing chord layer in {path}")
        for event in chords[index]["data"]:
            start = event["time"]
            yield start, start + event["duration"], event["value"]
        return
    import mirdata
    annotation = mirdata.initialize(dataset, data_home=str(directory)).track(track).chords_full
    if annotation is not None:
        for (start, end), label in zip(annotation.intervals, annotation.labels):
            yield start, end, label


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dataset", choices=["billboard", "guitarset", "isophonics",
                                            "medleydb", "musicbrainz"])
    parser.add_argument("directory", type=Path)
    parser.add_argument("track")
    parser.add_argument("--audio-root", type=Path, help="MedleyDB folder containing track folders")
    parser.add_argument("--leadsheet", action="store_true", help="GuitarSet written chords")
    args = parser.parse_args()
    if args.leadsheet and args.dataset != "guitarset":
        parser.error("--leadsheet requires guitarset")
    if args.audio_root and args.dataset != "medleydb":
        parser.error("--audio-root requires medleydb")
    if args.dataset == "musicbrainz":
        print(json.dumps(recording(args.directory / (args.track + ".json"))))
    elif args.dataset == "medleydb":
        print(json.dumps(medley(args.directory, args.track, args.audio_root)))
    else:
        rows = list(intervals(args.dataset, args.directory, args.track, args.leadsheet))
        if not rows:
            parser.error(f"Missing annotation for {args.track}")
        for start, end, label in rows:
            print(f"{start:.9f}\t{end:.9f}\t{label}")


if __name__ == "__main__":
    main()
