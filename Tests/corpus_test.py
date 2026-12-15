"""Run python Tests/corpus_test.py with PyYAML installed."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from dataset_reference import intervals, medley, recording


def test_local_sources():
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / "T.lab").write_text("\ufeff0 1 C:maj/3\n", encoding="utf-8")
        assert list(intervals("isophonics", root, "T")) == [(0, 1, "C:maj/3")]
        layers = [{"namespace": "chord", "data": [{"time": 1, "duration": 2, "value": c}]}
                  for c in ["C:maj", "C:maj/3"]]
        (root / "annotation").mkdir()
        (root / "annotation/T.jams").write_text(json.dumps({"annotations": layers}))
        assert list(intervals("guitarset", root, "T")) == [(1, 3, "C:maj/3")]
        assert list(intervals("guitarset", root, "T", True)) == [(1, 3, "C:maj")]
        path = root / "T.json"
        path.write_text(json.dumps({"id": "T", "title": "Song", "artist-credit": [
            {"name": "A", "joinphrase": " & "}, {"artist": {"name": "B"}}]}))
        assert recording(path)["artist"] == "A & B"
        (root / "T_METADATA.yaml").write_text("""mix_filename: mix.wav
stem_dir: stems
stems:
  S01: {instrument: bass drum, filename: kick.wav}
  S02: {instrument: electric bass, filename: bass.wav}
""")
        audio = root / "Audio"
        (audio / "T").mkdir(parents=True)
        (audio / "T/mix.wav").touch()
        meta = medley(root, "T", audio)
        assert meta["bass_stems"] == meta["missing_audio"] == [str(audio / "T/stems/bass.wav")]


if __name__ == "__main__":
    test_local_sources()
