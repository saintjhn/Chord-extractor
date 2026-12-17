"""Check staged CMake outputs and simulate NSIS file placement without running NSIS."""
from pathlib import Path
import re
import sys


def check(stage, manifest):
    root = Path(__file__).resolve().parents[1]
    stage = stage.resolve()
    bundles = ("Chord Extractor.vst3", "Chord Extractor FX.vst3")
    runtime = ("onnxruntime.dll", "onnxruntime_providers_shared.dll")
    expected = {"InstallModel.exe"}
    for bundle in bundles:
        expected.update(f"{bundle}/Contents/x86_64-win/{name}" for name in (bundle, *runtime))
    listed = {Path(line).resolve().relative_to(stage).as_posix()
              for line in manifest.read_text(encoding="utf-8").splitlines()}
    if expected != listed:
        raise ValueError(f"Unexpected CMake manifest entries or omissions: {expected ^ listed}")
    for name in expected:
        with (stage / name).open("rb") as binary:
            if binary.read(2) != b"MZ":
                raise ValueError(f"Invalid staged binary: {name}")

    destinations = {}
    folder = None
    script = (root / "installer.nsi").read_text(encoding="utf-8")
    if 'InstallDir "$COMMONFILES64\\VST3"' not in script.splitlines():
        raise ValueError("Unexpected VST3 install directory")
    for line in script.splitlines():
        line = line.strip()
        if not line.startswith(("SetOutPath ", "File ")):
            continue
        match = re.fullmatch(r'(SetOutPath|File) "([^"]+)"', line)
        if not match:
            raise ValueError(line)
        command, name = match.groups()
        name = name.replace("\\", "/")
        if ".." in name.split("/") or name.startswith("/") or ":" in name:
            raise ValueError(line)
        if command == "SetOutPath":
            if not name.startswith("$INSTDIR/"):
                raise ValueError(line)
            folder = name.removeprefix("$INSTDIR/")
            if not any(folder.startswith(bundle + "/Contents/") for bundle in bundles):
                raise ValueError(line)
            continue
        base = stage if name.startswith("dist/") else root
        sources = list(base.glob(name.removeprefix("dist/")))
        if not sources or not folder:
            raise ValueError(line)
        for source in sources:
            target = f"{folder}/{source.name}"
            if target in destinations or not source.is_file():
                raise ValueError(target)
            destinations[target] = source
    for name in expected:
        target = f"{bundles[0]}/Contents/Resources/{name}" if name == "InstallModel.exe" else name
        if destinations.get(target) != stage / name:
            raise ValueError(f"Missing or misplaced file: {target}")
    for bundle in bundles:
        for name in ("DIAGNOSTICO-IA.md", "Licenses/ONNXRuntime.txt"):
            if f"{bundle}/Contents/Resources/{name}" not in destinations:
                raise ValueError(f"Missing {name} in {bundle}")
    print(f"Verified {len(expected)} binaries and {len(destinations)} NSIS destinations")


if __name__ == "__main__":
    check(Path(sys.argv[1]), Path(sys.argv[2]))
