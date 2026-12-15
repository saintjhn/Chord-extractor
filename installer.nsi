Unicode true
Target amd64-unicode
Name "Chord Extractor 0.1.2"
OutFile "ChordExtractor-Setup-x64.exe"
RequestExecutionLevel admin
InstallDir "$COMMONFILES64\VST3"
Page directory
Page instfiles
Section
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\x86_64-win"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\Chord Extractor.vst3"
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\Resources"
 File "README.md"
 File "Tools\MIDI.html"
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\Resources\Licenses"
 File "Licenses\*.txt"
SectionEnd
