"""Generate librosa CQT chroma for one local clip. Install librosa>=0.10.
The output NPZ contains seconds, a 12-by-frame chroma matrix and estimated tuning in cents.
"""
import argparse
import numpy as np


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("audio")
    parser.add_argument("output")
    args = parser.parse_args()
    import librosa
    audio, rate = librosa.load(args.audio, sr=22050, mono=True)
    tuning = librosa.estimate_tuning(y=audio, sr=rate)
    chroma = librosa.feature.chroma_cqt(y=audio, sr=rate, tuning=tuning)
    np.savez_compressed(args.output, seconds=librosa.times_like(chroma, sr=rate),
                        chroma=chroma, tuning_cents=100*tuning)


if __name__ == "__main__":
    main()
