Unicode true
Target amd64-unicode
Name "Chord Extractor 0.5.0-rc1"
OutFile "ChordExtractor-Setup-x64.exe"
RequestExecutionLevel admin
InstallDir "$COMMONFILES64\VST3"
Page directory
Page instfiles
Section
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\x86_64-win"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\Chord Extractor.vst3"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\onnxruntime.dll"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\onnxruntime_providers_shared.dll"
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\Resources"
 File "README.md"
 File "Tools\MIDI.html"
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\Resources\Licenses"
 File "Licenses\*.txt"
 SetOutPath "$INSTDIR\Chord Extractor FX.vst3\Contents\x86_64-win"
 File "dist\Chord Extractor FX.vst3\Contents\x86_64-win\*.*"
 SetOutPath "$INSTDIR\Chord Extractor FX.vst3\Contents\Resources\Licenses"
 File "Licenses\*.txt"
SectionEnd
