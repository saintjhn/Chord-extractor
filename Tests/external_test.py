"""Run with python Tests/external_test.py. No model dependencies."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import mido
import external


class ExternalTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)

    @patch("external.run")
    def test_crema(self, run):
        ref = self.folder / "ref.lab"
        ref.write_text("0 1 C:maj\n1 2 G:min\n")
        data = [dict(time=i, duration=1, value=v) for i, v in enumerate(["C:maj", "G:min"])]
        (self.folder / "result.jams").write_text(json.dumps({
            "annotations": [{"namespace": "chord", "data": data}]}))
        self.assertEqual(external.crema("mix.wav", ref, self.folder)["majmin"], 1)

    @patch("external.run")
    def test_demucs(self, run):
        midi = mido.MidiFile()
        track = midi.add_track("Bass")
        track.extend([mido.Message("note_on", note=40), mido.Message("note_off", note=40, time=480)])
        ref = self.folder / "ref.mid"
        midi.save(ref)
        midi.save(self.folder / "hybrid.mid")
        scores = external.demucs("mix.wav", ref, self.folder, "measure", "runtime", "model")
        self.assertEqual(scores["matched"], 1)
        self.assertEqual(run.call_args.args[1], self.folder / "htdemucs" / "bass.wav")


if __name__ == "__main__":
    unittest.main()
