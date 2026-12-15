"""Export one local mirdata track as aligned Harte intervals for evaluate_chords.py.
Install mirdata. Supply a populated dataset directory and a track ID from its index.
"""
import argparse
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dataset", choices=["billboard", "guitarset"])
    parser.add_argument("directory")
    parser.add_argument("track")
    args = parser.parse_args()
    import mirdata
    dataset = mirdata.initialize(args.dataset, data_home=args.directory)
    track = dataset.track(args.track)
    field = "chords_full" if args.dataset == "billboard" else "inferred_chords"
    annotation = getattr(track, field)
    if annotation is None:
        sys.exit(f"Missing annotation for {args.track}")
    for (start, end), label in zip(annotation.intervals, annotation.labels):
        print(f"{start:.9f}\t{end:.9f}\t{label}")


if __name__ == "__main__":
    main()
